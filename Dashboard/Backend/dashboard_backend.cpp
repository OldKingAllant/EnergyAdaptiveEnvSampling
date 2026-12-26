#include "dashboard_backend.hpp"

#include <simpleble/SimpleBLE.h>
#include <simpleble/Adapter.h>

#include <magic_enum/magic_enum.hpp>

#include <iostream>
#include <chrono>
#include <mutex>
#include <ranges>

namespace backend {
    /* Env. sensing UUID 937F0001-BD92-4EC1-A4C9-62B54EC43193 */
    static const uint8_t ENV_SERVICE_UUID[16] = {
        0x93, 0x31, 0xC4, 0x4E, 0xB5, 0x62, 0xC9, 0xA4,
        0xC1, 0x4E, 0x92, 0xBD, 0x01, 0x00, 0x7F, 0x93,
    };

    static const std::string ENV_SERVICE_UUID_STR = "937F0001-BD92-4EC1-A4C9-62B54EC43193";

    /* Temperature char UUID 937F0002-BD92-4EC1-A4C9-62B54EC43193 */
    static const uint8_t TEMP_CHAR_UUID[16] = {
        0x93, 0x31, 0xC4, 0x4E, 0xB5, 0x62, 0xC9, 0xA4,
        0xC1, 0x4E, 0x92, 0xBD, 0x02, 0x00, 0x7F, 0x93,
    };

    static const std::string TEMP_CHAR_UUID_STR = "937F0002-BD92-4EC1-A4C9-62B54EC43193";

    /* Humidity char UUID 937F0003-BD92-4EC1-A4C9-62B54EC43193 */
    static const uint8_t HUM_CHAR_UUID[16] = {
        0x93, 0x31, 0xC4, 0x4E, 0xB5, 0x62, 0xC9, 0xA4,
        0xC1, 0x4E, 0x92, 0xBD, 0x03, 0x00, 0x7F, 0x93,
    };

    static const std::string HUM_CHAR_UUID_STR = "937F0003-BD92-4EC1-A4C9-62B54EC43193";

    static const std::string CLIENT_CHAR_CONFIG_UUID_STR = "00002902-0000-1000-8000-00805f9b34fb";

    Sensor::Sensor(std::string const& _name) :
        m_sensor_name{_name},
        m_sensor_thread{},
        m_is_connected{false},
        m_access_mux{},
        m_handle{std::nullopt},
        m_to_sensor_cv{},
        m_from_sensor_cv{},
        m_to_sensor_mux{},
        m_from_sensor_mux{},
        m_sensor_cmds{},
        m_sensor_responses{}
    {
    }

    std::expected<std::unique_ptr<Sensor>, SensorError> Sensor::CreateSensor(std::string const& _name) {
        if (!SimpleBLE::Adapter::bluetooth_enabled()) {
            return std::unexpected{ SensorError::BLUETOOTH_OFF };
        }

        auto adapters = SimpleBLE::Adapter::get_adapters();

        if (adapters.empty()) {
            return std::unexpected{ SensorError::BLUETOOTH_NO_ADAPTERS };
        }

        std::println(std::cout,     "[BLUETOOTH] Adapters");
        for (auto& adapter : adapters) {
            std::println(std::cout, "            Identifier: {}, Address: {}", adapter.identifier(), adapter.address());
        }
        std::println(std::cout, "[BLUETOOTH] End adapters");

        auto sensor = std::make_unique<Sensor>(_name);

        sensor->Start(adapters.front());

        return sensor;
    }

    void Sensor::Start(SimpleBLE::Adapter& _adapter) {
        if (m_sensor_thread.joinable()) {
            return;
        }
        m_sensor_thread = std::jthread{ [this, _adapter](std::stop_token _tok) {
            this->SensorThread(_adapter, _tok);
        } };
    }

    void Sensor::Stop() {
        if (!m_sensor_thread.joinable()) {
            return;
        }
        m_sensor_thread.get_stop_source().request_stop();
        m_to_sensor_cv.notify_all();
        m_sensor_thread.join();
    }

    void Sensor::SensorThread(SimpleBLE::Adapter _adapter, std::stop_token _tok) {
        _adapter.set_callback_on_scan_found([this](SimpleBLE::Peripheral _peri) {
            std::println(std::cout, "[BLUETOOTH] Found periperhal: {}", _peri.identifier());
            std::println(std::cout, "            Address         : {}", _peri.address());
            std::println(std::cout, "            Address Type    : {}", magic_enum::enum_name(_peri.address_type()));
            std::println(std::cout, "            Connectable     : {}", _peri.is_connectable());

            if (_peri.identifier() == this->m_sensor_name) {
                std::scoped_lock _lk{ this->m_access_mux };
                this->m_handle = _peri;
            }
        });

        _adapter.scan_start();

        while (!_tok.stop_requested()) {
            using namespace std::chrono_literals;
            std::this_thread::sleep_for(100ms);

            {
                std::scoped_lock _lk{ this->m_access_mux };
                if (m_handle.has_value()) {
                    break;
                }
            }
        }

        _adapter.scan_stop();

        if (m_handle.has_value()) {
            std::println(std::cout, "[BLUETOOTH] Found sensor");
            std::println(std::cout, "            Address: {}", m_handle.value().address());
        }
        else {
            return;
        }

        if (!m_handle.value().is_connectable()) {
            std::println(std::cout, "[BLUETOOTH] SENSOR NOT CONNECTABLE");
            return;
        }

        std::println(std::cout, "[BLUETOOTH] Connecting to sensor");
        while (true) {
            try {
                m_handle.value().connect();
                break;
            } catch (std::exception const& _e) {
                std::println(std::cout, "[BLUETOOTH] Caught exception while connecting: {}", _e.what());
                std::println(std::cout, "[BLUETOOTH] Quit");
                return;
            }
        }

        auto maybe_service = std::ranges::to<std::vector>(m_handle.value().services() | 
            std::views::filter([](SimpleBLE::Service _service) {
                return (_service.uuid() | std::views::transform([](char c) {return std::toupper(c); }) | std::ranges::to<std::string>()) == ENV_SERVICE_UUID_STR;
            }));
        if (maybe_service.empty()) {
            std::println(std::cout, "[BLUETOOTH] Env. sensing service not found");
            return;
        }
        std::println(std::cout, "[BLUETOOTH] Connected");

        for (auto& service : m_handle.value().services()) {
            std::println(std::cout,     "[BLUETOOTH] Service {}", service.uuid());
            for (auto& _char : service.characteristics()) {
                std::println(std::cout, "----------- Char: {} ----------", _char.uuid());
                auto capabilities = _char.capabilities();
                for (auto idx = 0; idx < capabilities.size(); idx++) {
                    std::println(std::cout, "Capability {} : {}", idx, capabilities[idx]);
                }
                auto descriptors = _char.descriptors();
                for(auto idx = 0; idx < descriptors.size(); idx++) {
                    std::println(std::cout, "Descriptor {} : {}", idx, descriptors[idx].uuid());
                }
            }
        }

        {
            std::scoped_lock _lk{ this->m_access_mux };
            m_is_connected.store(true);
        }

        m_handle.value().set_callback_on_disconnected([this]() {
            std::scoped_lock _lk{ this->m_access_mux };
            m_is_connected.store(false);
            m_to_sensor_cv.notify_all();
            m_from_sensor_cv.notify_all();
        });

        while (!_tok.stop_requested() && m_is_connected.load()) {
            {
                std::unique_lock _to_lk{ m_to_sensor_mux };
                m_to_sensor_cv.wait(_to_lk, [this, _tok]() {
                    return !m_is_connected.load() || _tok.stop_requested() || !m_sensor_cmds.empty();
                });
            }
            
            if (!_tok.stop_requested() && m_is_connected.load()) {
                try {
                    ProcessCommands();
                }
                catch (std::exception const& _e) {
                    std::println(std::cout, "[BLUETOOTH] Caught exception while processing command : {}", _e.what());
                    m_is_connected.store(false);
                    m_from_sensor_cv.notify_all();
                }
            }
        }

        if (m_is_connected.load()) {
            m_handle.value().disconnect();
        }
        std::println(std::cout, "[BLUETOOTH] Disconnected");

        {
            std::scoped_lock _lk{ this->m_access_mux };
            m_is_connected.store(false);
        }
    }

    void Sensor::ProcessCommands() {
        std::unique_lock _lk{ m_to_sensor_mux };

        while (!m_sensor_cmds.empty()) {
            auto cmd = m_sensor_cmds.back();
            m_sensor_cmds.pop_back();
            _lk.unlock();
            {
                switch (cmd.type)
                {
                case SensorCommandType::READ_TEMP:
                    ReadTemp();
                    break;
                case SensorCommandType::READ_HUM:
                    ReadHum();
                    break;
                case SensorCommandType::GET_TEMP_NOTIFY_ENABLE:
                    GetTempNotifyEnable();
                    break;
                case SensorCommandType::GET_HUM_NOTIFY_ENABLE:
                    GetHumNotifyEnable();
                    break;
                case SensorCommandType::SET_TEMP_NOTIFY_ENABLE:
                    SetTempNotifyEnable((bool)cmd.data);
                    break;
                case SensorCommandType::SET_HUM_NOTIFY_ENABLE:
                    SetHumNotifyEnable((bool)cmd.data);
                    break;
                default:
                    PushResponse({ .type = SensorResponseType::INVALID_COMMAND });
                    break;
                }
            }
            _lk.lock();
        }
    }

    void Sensor::ReadTemp() {
        auto env_service = ENV_SERVICE_UUID_STR | std::views::transform([](char c) {return std::tolower(c); }) | 
            std::ranges::to<std::string>();
        auto temp_char = TEMP_CHAR_UUID_STR | std::views::transform([](char c) {return std::tolower(c); }) |
            std::ranges::to<std::string>();
        auto response = m_handle.value().read(env_service, temp_char);
        auto temp = (int32_t)((int16_t)response[0] | ((int16_t)response[1] << 8));
        PushResponse({ .type = SensorResponseType::TEMP_VALUE, .data = (uint32_t)temp });
    }

    void Sensor::ReadHum() {
        auto env_service = ENV_SERVICE_UUID_STR | std::views::transform([](char c) {return std::tolower(c); }) |
            std::ranges::to<std::string>();
        auto hum_char = HUM_CHAR_UUID_STR | std::views::transform([](char c) {return std::tolower(c); }) |
            std::ranges::to<std::string>();
        auto response = m_handle.value().read(env_service, hum_char);
        auto hum = ((uint16_t)response[0] | ((uint16_t)response[1] << 8));
        PushResponse({ .type = SensorResponseType::HUM_VALUE, .data = (uint32_t)hum });
    }

    void Sensor::GetTempNotifyEnable() {
        auto env_service = ENV_SERVICE_UUID_STR | std::views::transform([](char c) {return std::tolower(c); }) |
            std::ranges::to<std::string>();
        auto temp_char = TEMP_CHAR_UUID_STR | std::views::transform([](char c) {return std::tolower(c); }) |
            std::ranges::to<std::string>();
        auto response = m_handle.value().read(env_service, temp_char, CLIENT_CHAR_CONFIG_UUID_STR);
        auto enable = (uint32_t)response[0] & 1;
        PushResponse({ .type = SensorResponseType::GET_TEMP_NOTIFY_RESPONSE, .data = (uint32_t)enable });
    }

    void Sensor::GetHumNotifyEnable() {
        auto env_service = ENV_SERVICE_UUID_STR | std::views::transform([](char c) {return std::tolower(c); }) |
            std::ranges::to<std::string>();
        auto hum_char = HUM_CHAR_UUID_STR | std::views::transform([](char c) {return std::tolower(c); }) |
            std::ranges::to<std::string>();
        auto response = m_handle.value().read(env_service, hum_char, CLIENT_CHAR_CONFIG_UUID_STR);
        auto enable = (uint32_t)response[0] & 1;
        PushResponse({ .type = SensorResponseType::GET_HUM_NOTIFY_RESPONSE, .data = (uint32_t)enable });
    }

    void Sensor::SetTempNotifyEnable(bool _enable) {
        auto env_service = ENV_SERVICE_UUID_STR | std::views::transform([](char c) {return std::tolower(c); }) |
            std::ranges::to<std::string>();
        auto temp_char = TEMP_CHAR_UUID_STR | std::views::transform([](char c) {return std::tolower(c); }) |
            std::ranges::to<std::string>();
        if (!_enable) {
            m_handle.value().unsubscribe(env_service, temp_char);
        }
        else {
            m_handle.value().notify(env_service, temp_char, [this](auto _payload) {
                auto temp = (int32_t)((int16_t)_payload[0] | ((int16_t)_payload[1] << 8));
                PushResponse({ .type = SensorResponseType::TEMP_NOTIFY, .data = (uint32_t)temp });
            });
        }
        PushResponse(SensorResponse{ .type = SensorResponseType::SET_TEMP_NOTIFY_RESPONSE, .data = 0x1 });
    }

    void Sensor::SetHumNotifyEnable(bool _enable) {
        auto env_service = ENV_SERVICE_UUID_STR | std::views::transform([](char c) {return std::tolower(c); }) |
            std::ranges::to<std::string>();
        auto hum_char = HUM_CHAR_UUID_STR | std::views::transform([](char c) {return std::tolower(c); }) |
            std::ranges::to<std::string>();
        if (!_enable) {
            m_handle.value().unsubscribe(env_service, hum_char);
        }
        else {
            m_handle.value().notify(env_service, hum_char, [this](auto _payload) {
                auto hum = ((uint16_t)_payload[0] | ((uint16_t)_payload[1] << 8));
                PushResponse({ .type = SensorResponseType::HUM_NOTIFY, .data = (uint32_t)hum });
            });
        }
        PushResponse(SensorResponse{ .type = SensorResponseType::SET_HUM_NOTIFY_RESPONSE, .data = 0x1 });
    }

    std::optional<SensorError> Sensor::PushCommand(SensorCommand _cmd) {
        if (!m_is_connected.load()) {
            return SensorError::NOT_CONNECTED;
        }

        std::unique_lock _lk{ m_to_sensor_mux };
        m_sensor_cmds.push_front(_cmd);
        m_to_sensor_cv.notify_all();

        return std::nullopt;
    }

    void Sensor::PushResponse(SensorResponse _response) {
        std::unique_lock _lk{ m_from_sensor_mux };
        m_sensor_responses.push_front(_response);
        m_from_sensor_cv.notify_all();
    }

    std::expected<SensorResponse, SensorError> Sensor::AwaitResponse(size_t _ms) {
        if (!m_is_connected.load()) {
            return std::unexpected{ SensorError::NOT_CONNECTED };
        }

        auto begin = std::chrono::high_resolution_clock::now();
        auto end = begin + std::chrono::milliseconds{ _ms };

        while (true)
        {
            std::unique_lock _lk{ m_from_sensor_mux };
            if (!m_sensor_responses.empty()) {
                auto response = m_sensor_responses.back();
                m_sensor_responses.pop_back();
                return response;
            }
            
            m_from_sensor_cv.wait_until(_lk, end, [this]() {
                return !m_sensor_responses.empty() || !m_is_connected.load();
            });

            if (!m_is_connected.load()) {
                return std::unexpected{ SensorError::NOT_CONNECTED };
            }

            auto now = std::chrono::high_resolution_clock::now();
            if (now >= end) {
                break;
            }
        }

        return std::unexpected{ SensorError::TIMEOUT };
    }

    std::expected<std::optional<SensorResponse>, SensorError> Sensor::GetResponseNonblocking() {
        if (!m_is_connected.load()) {
            return std::unexpected{ SensorError::NOT_CONNECTED };
        }

        // I know this is blocking in a practical sense,
        // but the mutex is held by the other thread
        // literally only when it pushes something to the
        // queue. 
        std::unique_lock _lk{ m_from_sensor_mux, std::defer_lock };
        
        while(!_lk.try_lock() && m_is_connected.load()) {
            std::this_thread::yield();
        }

        if (!m_is_connected.load()) {
            return std::unexpected{ SensorError::NOT_CONNECTED };
        }

        if (!m_sensor_responses.empty()) {
            auto response = m_sensor_responses.back();
            m_sensor_responses.pop_back();
            return response;
        }

        return std::nullopt;
    }

    Sensor::~Sensor() {
        Stop();
    }
}