#pragma once

#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_set>

struct DonationEvent {
    double amount = 0.0;
    std::string currency = "RUB";
    std::string username = "Anonymous";
    std::string source;
};

using DonationCallback = std::function<void(const DonationEvent &)>;

class DonationManager {
public:
    explicit DonationManager(DonationCallback cb);
    ~DonationManager();

    DonationManager(const DonationManager &) = delete;
    DonationManager &operator=(const DonationManager &) = delete;

    void Configure(const std::string &da_token, const std::string &dx_token);
    void Stop();

private:
    void RunDonationAlerts(std::string token, std::atomic<bool> *stop_flag);
    void RunDonateX(std::string token, std::atomic<bool> *stop_flag);

    DonationCallback callback_;
    std::mutex mutex_;

    std::mutex handle_mutex_;
    void *da_handle_ = nullptr;
    void *dx_handle_ = nullptr;

    std::string da_token_;
    std::atomic<bool> da_stop_{false};
    std::thread da_thread_;

    std::string dx_token_;
    std::atomic<bool> dx_stop_{false};
    std::thread dx_thread_;
};
