#include "net_clients.h"

#include <windows.h>
#include <winhttp.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <sstream>
#include <vector>

namespace {

std::wstring ToWide(const std::string &s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), &w[0], n);
    return w;
}

std::string UrlEncode(const std::string &s) {
    static const char *hex = "0123456789ABCDEF";
    std::string out;
    out.reserve(s.size() * 3);
    for (unsigned char c : s) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            out.push_back(static_cast<char>(c));
        } else {
            out.push_back('%');
            out.push_back(hex[(c >> 4) & 0xF]);
            out.push_back(hex[c & 0xF]);
        }
    }
    return out;
}

std::string ExtractToken(const std::string &raw) {
    std::string s = raw;
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.erase(s.begin());
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.pop_back();
    if (s.empty()) return "";

    if (s.rfind("http://", 0) == 0 || s.rfind("https://", 0) == 0) {
        size_t q = s.find('?');
        if (q != std::string::npos) {
            std::string query = s.substr(q + 1);
            size_t pos = 0;
            while (pos < query.size()) {
                size_t amp = query.find('&', pos);
                std::string pair = (amp == std::string::npos) ? query.substr(pos) : query.substr(pos, amp - pos);
                if (pair.rfind("token=", 0) == 0) {
                    return pair.substr(6);
                }
                if (amp == std::string::npos) break;
                pos = amp + 1;
            }
        }
    }

    if (s.size() > 7 && _strnicmp(s.c_str(), "bearer ", 7) == 0) {
        s = s.substr(7);
        while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.erase(s.begin());
    }
    return s;
}

// Lightweight JSON helpers for flat/nested payloads
bool FindJsonValueStart(const std::string &json, const std::string &key, size_t &val_pos) {
    std::string needle = "\"" + key + "\"";
    size_t pos = 0;
    while ((pos = json.find(needle, pos)) != std::string::npos) {
        size_t after = pos + needle.size();
        while (after < json.size() && std::isspace(static_cast<unsigned char>(json[after]))) ++after;
        if (after < json.size() && json[after] == ':') {
            ++after;
            while (after < json.size() && std::isspace(static_cast<unsigned char>(json[after]))) ++after;
            val_pos = after;
            return true;
        }
        pos = after;
    }
    return false;
}

bool JsonGetString(const std::string &json, const std::string &key, std::string &out) {
    size_t p = 0;
    if (!FindJsonValueStart(json, key, p) || p >= json.size() || json[p] != '"') return false;
    ++p;
    out.clear();
    while (p < json.size()) {
        char c = json[p++];
        if (c == '\\' && p < json.size()) {
            char esc = json[p++];
            if (esc == '"' || esc == '\\' || esc == '/') out.push_back(esc);
            else if (esc == 'n') out.push_back('\n');
            else if (esc == 'r') out.push_back('\r');
            else if (esc == 't') out.push_back('\t');
            else out.push_back(esc);
        } else if (c == '"') {
            return true;
        } else {
            out.push_back(c);
        }
    }
    return false;
}

bool JsonGetNumber(const std::string &json, const std::string &key, double &out) {
    size_t p = 0;
    if (!FindJsonValueStart(json, key, p) || p >= json.size()) return false;
    if (json[p] == '"') {
        std::string str;
        if (!JsonGetString(json, key, str)) return false;
        char *endp = nullptr;
        double v = std::strtod(str.c_str(), &endp);
        if (endp == str.c_str()) return false;
        out = v;
        return true;
    }
    char *endp = nullptr;
    double v = std::strtod(json.c_str() + p, &endp);
    if (endp == json.c_str() + p) return false;
    out = v;
    return true;
}

std::string UnescapeJsonStringPayload(const std::string &s) {
    // DonationAlerts sends 42["donation","{\"id\":...}"]
    size_t comma = s.find(',');
    if (comma == std::string::npos) return s;
    size_t p = comma + 1;
    while (p < s.size() && std::isspace(static_cast<unsigned char>(s[p]))) ++p;
    if (p < s.size() && s[p] == '"') {
        ++p;
        std::string out;
        while (p < s.size()) {
            char c = s[p++];
            if (c == '\\' && p < s.size()) {
                char esc = s[p++];
                if (esc == '"' || esc == '\\' || esc == '/') out.push_back(esc);
                else if (esc == 'n') out.push_back('\n');
                else if (esc == 'r') out.push_back('\r');
                else if (esc == 't') out.push_back('\t');
                else out.push_back(esc);
            } else if (c == '"') {
                return out;
            } else {
                out.push_back(c);
            }
        }
    }
    return s.substr(p);
}

void SleepInterruptible(std::atomic<bool> *stop_flag, int ms) {
    for (int i = 0; i < ms / 100 && !stop_flag->load(); ++i) {
        Sleep(100);
    }
}

bool WinHttpSendText(HINTERNET ws, const std::string &text) {
    DWORD err = WinHttpWebSocketSend(
        ws, WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE,
        const_cast<char *>(text.data()), static_cast<DWORD>(text.size()));
    return err == NO_ERROR;
}

bool WinHttpRecvText(HINTERNET ws, std::string &out, bool &timed_out) {
    out.clear();
    timed_out = false;
    char buf[8192];
    while (true) {
        DWORD read_bytes = 0;
        WINHTTP_WEB_SOCKET_BUFFER_TYPE btype = WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE;
        DWORD err = WinHttpWebSocketReceive(ws, buf, sizeof(buf), &read_bytes, &btype);
        if (err == ERROR_WINHTTP_TIMEOUT) {
            timed_out = true;
            return true;
        }
        if (err != NO_ERROR) return false;
        if (btype == WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE) return false;
        if (read_bytes > 0) out.append(buf, read_bytes);
        if (btype == WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE ||
            btype == WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE) {
            return true;
        }
    }
}

}  // namespace

DonationManager::DonationManager(DonationCallback cb) : callback_(std::move(cb)) {}

DonationManager::~DonationManager() {
    Stop();
}

void DonationManager::Configure(const std::string &da_token, const std::string &dx_token) {
    std::string clean_da = ExtractToken(da_token);
    std::string clean_dx = ExtractToken(dx_token);

    std::lock_guard<std::mutex> lock(mutex_);
    if (clean_da != da_token_) {
        da_stop_.store(true);
        {
            std::lock_guard<std::mutex> hl(handle_mutex_);
            if (da_handle_) {
                WinHttpCloseHandle(static_cast<HINTERNET>(da_handle_));
                da_handle_ = nullptr;
            }
        }
        if (da_thread_.joinable()) da_thread_.join();
        da_token_ = clean_da;
        if (!da_token_.empty()) {
            da_stop_.store(false);
            da_thread_ = std::thread(&DonationManager::RunDonationAlerts, this, da_token_, &da_stop_);
        }
    }

    if (clean_dx != dx_token_) {
        dx_stop_.store(true);
        {
            std::lock_guard<std::mutex> hl(handle_mutex_);
            if (dx_handle_) {
                WinHttpCloseHandle(static_cast<HINTERNET>(dx_handle_));
                dx_handle_ = nullptr;
            }
        }
        if (dx_thread_.joinable()) dx_thread_.join();
        dx_token_ = clean_dx;
        if (!dx_token_.empty()) {
            dx_stop_.store(false);
            dx_thread_ = std::thread(&DonationManager::RunDonateX, this, dx_token_, &dx_stop_);
        }
    }
}

void DonationManager::Stop() {
    std::lock_guard<std::mutex> lock(mutex_);
    da_stop_.store(true);
    dx_stop_.store(true);
    {
        std::lock_guard<std::mutex> hl(handle_mutex_);
        if (da_handle_) {
            WinHttpCloseHandle(static_cast<HINTERNET>(da_handle_));
            da_handle_ = nullptr;
        }
        if (dx_handle_) {
            WinHttpCloseHandle(static_cast<HINTERNET>(dx_handle_));
            dx_handle_ = nullptr;
        }
    }
    if (da_thread_.joinable()) da_thread_.join();
    if (dx_thread_.joinable()) dx_thread_.join();
}

void DonationManager::RunDonationAlerts(std::string token, std::atomic<bool> *stop_flag) {
    while (!stop_flag->load()) {
        HINTERNET hSession = WinHttpOpen(L"OBS-GTA-Donation-HUD/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, nullptr, nullptr, 0);
        HINTERNET hConnect = hSession ? WinHttpConnect(hSession, L"socket.donationalerts.com", 443, 0) : nullptr;
        HINTERNET hRequest = hConnect ? WinHttpOpenRequest(hConnect, L"GET", L"/socket.io/?EIO=3&transport=websocket", nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE) : nullptr;

        if (hRequest) {
            WinHttpSetOption(hRequest, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0);
            DWORD timeout = 15000;
            WinHttpSetOption(hRequest, WINHTTP_OPTION_RECEIVE_TIMEOUT, &timeout, sizeof(timeout));

            if (WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, nullptr, 0, 0, 0) &&
                WinHttpReceiveResponse(hRequest, nullptr)) {
                HINTERNET ws = WinHttpWebSocketCompleteUpgrade(hRequest, 0);
                WinHttpCloseHandle(hRequest);
                hRequest = nullptr;

                if (ws) {
                    {
                        std::lock_guard<std::mutex> hl(handle_mutex_);
                        da_handle_ = ws;
                    }
                    bool authed = false;
                    auto last_ping = std::chrono::steady_clock::now();
                    std::string msg;

                    while (!stop_flag->load()) {
                        auto now = std::chrono::steady_clock::now();
                        if (std::chrono::duration_cast<std::chrono::seconds>(now - last_ping).count() >= 20) {
                            if (!WinHttpSendText(ws, "2")) break;
                            last_ping = now;
                        }

                        bool timed_out = false;
                        if (!WinHttpRecvText(ws, msg, timed_out)) break;
                        if (timed_out || msg.empty()) continue;

                        if (msg == "40" && !authed) {
                            authed = true;
                            std::string auth = "42[\"add-user\",{\"token\":\"" + token + "\",\"type\":\"minor\"}]";
                            if (!WinHttpSendText(ws, auth)) break;
                        } else if (msg.rfind("42[\"donation\"", 0) == 0) {
                            std::string payload = UnescapeJsonStringPayload(msg);
                            double amount = 0.0;
                            if (!JsonGetNumber(payload, "amount_main", amount)) {
                                JsonGetNumber(payload, "amount", amount);
                            }
                            if (amount > 0.0) {
                                DonationEvent ev;
                                ev.amount = amount;
                                ev.source = "donationalerts";
                                JsonGetString(payload, "currency", ev.currency);
                                JsonGetString(payload, "username", ev.username);
                                callback_(ev);
                            }
                        }
                    }
                    {
                        std::lock_guard<std::mutex> hl(handle_mutex_);
                        if (da_handle_ == ws) {
                            da_handle_ = nullptr;
                            WinHttpWebSocketClose(ws, WINHTTP_WEB_SOCKET_SUCCESS_CLOSE_STATUS, nullptr, 0);
                            WinHttpCloseHandle(ws);
                        }
                    }
                }
            }
        }

        if (hRequest) WinHttpCloseHandle(hRequest);
        if (hConnect) WinHttpCloseHandle(hConnect);
        if (hSession) WinHttpCloseHandle(hSession);

        SleepInterruptible(stop_flag, 5000);
    }
}

void DonationManager::RunDonateX(std::string token, std::atomic<bool> *stop_flag) {
    constexpr char kRS = '\x1e';
    std::unordered_set<std::string> seen_ids;

    while (!stop_flag->load()) {
        HINTERNET hSession = WinHttpOpen(L"OBS-GTA-Donation-HUD/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, nullptr, nullptr, 0);
        HINTERNET hConnect = hSession ? WinHttpConnect(hSession, L"donatex.gg", 443, 0) : nullptr;
        std::string conn_token;

        // 1. Negotiate SignalR connectionToken
        if (hConnect) {
            HINTERNET hNeg = WinHttpOpenRequest(
                hConnect, L"POST", L"/api/public-donations-hub/negotiate?negotiateVersion=1",
                nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE);
            if (hNeg) {
                std::wstring hdr = L"Authorization: Bearer " + ToWide(token) + L"\r\nAccept: application/json\r\n";
                if (WinHttpSendRequest(hNeg, hdr.c_str(), static_cast<DWORD>(hdr.size()), nullptr, 0, 0, 0) &&
                    WinHttpReceiveResponse(hNeg, nullptr)) {
                    std::string body;
                    DWORD avail = 0;
                    while (WinHttpQueryDataAvailable(hNeg, &avail) && avail > 0) {
                        std::string chunk(avail, '\0');
                        DWORD read = 0;
                        if (WinHttpReadData(hNeg, &chunk[0], avail, &read)) {
                            chunk.resize(read);
                            body += chunk;
                        }
                    }
                    JsonGetString(body, "connectionToken", conn_token);
                }
                WinHttpCloseHandle(hNeg);
            }
        }

        // 2. Connect SignalR WebSocket
        if (hConnect && !conn_token.empty() && !stop_flag->load()) {
            std::wstring ws_path = ToWide(
                "/api/public-donations-hub?id=" + UrlEncode(conn_token) +
                "&access_token=" + UrlEncode(token));
            HINTERNET hReq = WinHttpOpenRequest(hConnect, L"GET", ws_path.c_str(), nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE);
            if (hReq) {
                WinHttpSetOption(hReq, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0);
                DWORD timeout = 30000;
                WinHttpSetOption(hReq, WINHTTP_OPTION_RECEIVE_TIMEOUT, &timeout, sizeof(timeout));

                if (WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0, nullptr, 0, 0, 0) &&
                    WinHttpReceiveResponse(hReq, nullptr)) {
                    HINTERNET ws = WinHttpWebSocketCompleteUpgrade(hReq, 0);
                    WinHttpCloseHandle(hReq);
                    hReq = nullptr;

                    if (ws) {
                        {
                            std::lock_guard<std::mutex> hl(handle_mutex_);
                            dx_handle_ = ws;
                        }
                        WinHttpSendText(ws, std::string("{\"protocol\":\"json\",\"version\":1}") + kRS);
                        bool handshake_done = false;
                        std::string buffer;
                        std::string chunk;

                        bool timed_out = false;
                        while (!stop_flag->load() && WinHttpRecvText(ws, chunk, timed_out)) {
                            if (timed_out || chunk.empty()) continue;
                            buffer += chunk;
                            size_t sep = 0;
                            while ((sep = buffer.find(kRS)) != std::string::npos) {
                                std::string rec = buffer.substr(0, sep);
                                buffer.erase(0, sep + 1);
                                if (rec.empty()) continue;

                                if (!handshake_done) {
                                    handshake_done = true;
                                    std::string err;
                                    if (JsonGetString(rec, "error", err)) goto close_dx;
                                    continue;
                                }

                                double mtype = 0;
                                if (!JsonGetNumber(rec, "type", mtype)) continue;
                                int type_int = static_cast<int>(mtype);

                                if (type_int == 6) {
                                    WinHttpSendText(ws, std::string("{\"type\":6}") + kRS);
                                } else if (type_int == 7) {
                                    goto close_dx;
                                } else if (type_int == 1) {
                                    std::string inv_id;
                                    if (JsonGetString(rec, "invocationId", inv_id)) {
                                        WinHttpSendText(ws, "{\"type\":3,\"invocationId\":\"" + inv_id + "\"}" + kRS);
                                    }
                                    std::string target;
                                    if (JsonGetString(rec, "target", target) &&
                                        (target == "DonationCreated" || target == "DonationRerun")) {
                                        std::string id_str;
                                        if (JsonGetString(rec, "id", id_str)) {
                                            if (seen_ids.count(id_str)) continue;
                                            seen_ids.insert(id_str);
                                            if (seen_ids.size() > 200) seen_ids.clear();
                                        }
                                        double amount = 0.0;
                                        if (JsonGetNumber(rec, "amount", amount) && amount > 0.0) {
                                            DonationEvent ev;
                                            ev.amount = amount;
                                            ev.source = "donatex";
                                            JsonGetString(rec, "currency", ev.currency);
                                            JsonGetString(rec, "username", ev.username);
                                            callback_(ev);
                                        }
                                    }
                                }
                            }
                        }
                    close_dx:
                        {
                            std::lock_guard<std::mutex> hl(handle_mutex_);
                            if (dx_handle_ == ws) {
                                dx_handle_ = nullptr;
                                WinHttpWebSocketClose(ws, WINHTTP_WEB_SOCKET_SUCCESS_CLOSE_STATUS, nullptr, 0);
                                WinHttpCloseHandle(ws);
                            }
                        }
                    }
                }
                if (hReq) WinHttpCloseHandle(hReq);
            }
        }

        if (hConnect) WinHttpCloseHandle(hConnect);
        if (hSession) WinHttpCloseHandle(hSession);

        SleepInterruptible(stop_flag, 6000);
    }
}
