#include "dashboard_backend.hpp"

#include "dashboard_window.hpp"

#include <iostream>
#include <format>
#include <chrono>

int main(int argc, char* argv[]) {
    auto maybe_sensor = backend::Sensor::CreateSensor("MY-SENSOR");
    if (!maybe_sensor.has_value()) {
        std::println(std::cout, "[BLUETOOTH] Bluetooth is disabled, ENABLE BLUETOOTH");
        std::cin.get();
        std::exit(1);
    }

    auto sensor = std::move(maybe_sensor.value());

    auto maybe_dashboard = frontend::Dashboard::CreateDashboard(std::move(sensor), "Sensor dashboard");
    if (!maybe_dashboard.has_value()) {
        std::println(std::cout, "Error: {}", maybe_dashboard.error());
        std::cin.get();
        std::exit(1);
    }

    {
        auto dashboard = std::move(maybe_dashboard.value());
        dashboard.DashboardLoop();
    }

    std::cin.get();
    SDL_Quit();
}