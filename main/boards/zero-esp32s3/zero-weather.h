#pragma once
#include <atomic>
class Display;

class ZeroWeather {
public:
    explicit ZeroWeather(Display* display);
    void OnButton();
private:
    void Fetch();
    Display* display_;
    std::atomic<int> state_{0};
    std::atomic<bool> fetching_{false};
};
