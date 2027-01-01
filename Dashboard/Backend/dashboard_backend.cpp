#include "dashboard_backend.hpp"

#include <simpleble/SimpleBLE.h>
#include <simpleble/Adapter.h>

#include <magic_enum/magic_enum.hpp>

#include <iostream>
#include <chrono>
#include <mutex>
#include <ranges>
#include <future>
#include <algorithm>

namespace backend {
    /// <summary>
    /// Mandatory services
    /// </summary>
    /// 
    static const std::string ENV_SERVICE_UUID_STR = std::string{ "937F0001-BD92-4EC1-A4C9-62B54EC43193" }
    | std::views::transform([](char c) {return std::tolower(c); }) | std::ranges::to<std::string>();

    static const std::string TEMP_CHAR_UUID_STR = std::string{ "937F0002-BD92-4EC1-A4C9-62B54EC43193" }
    | std::views::transform([](char c) {return std::tolower(c); }) | std::ranges::to<std::string>();

    static const std::string HUM_CHAR_UUID_STR = std::string{ "937F0003-BD92-4EC1-A4C9-62B54EC43193" }
    | std::views::transform([](char c) {return std::tolower(c); }) | std::ranges::to<std::string>();

    static const std::string CLIENT_CHAR_CONFIG_UUID_STR = "00002902-0000-1000-8000-00805f9b34fb";

    /// Optional services

    static const std::string BATTERY_SERVICE_UUID_STR = std::string{ "F7CD0001-950E-4A19-BCA6-2C0D7E95FC6F" }
    | std::views::transform([](char c) {return std::tolower(c); }) | std::ranges::to<std::string>();

    static const std::string BATTERY_PLUGGED_UUID_STR = std::string{ "F7CD0002-950E-4A19-BCA6-2C0D7E95FC6F" }
    | std::views::transform([](char c) {return std::tolower(c); }) | std::ranges::to<std::string>();

    static const std::string BATTERY_LEVEL_UUID_STR = std::string{ "F7CD0003-950E-4A19-BCA6-2C0D7E95FC6F" }
    | std::views::transform([](char c) {return std::tolower(c); }) | std::ranges::to<std::string>();

    static const std::string DEBUG_SERVICE_UUID_STR = std::string{ "90530001-D702-4D03-9D88-EF034CF1783A" }
    | std::views::transform([](char c) {return std::tolower(c); }) | std::ranges::to<std::string>();

    static const std::string DEBUG_UART_ENABLE_UUID_STR = std::string{ "90530002-D702-4D03-9D88-EF034CF1783A" }
    | std::views::transform([](char c) {return std::tolower(c); }) | std::ranges::to<std::string>();

    static const std::string DEBUG_DEEP_SLEEP_DISABLE_UUID_STR = std::string{ "90530003-D702-4D03-9D88-EF034CF1783A" }
    | std::views::transform([](char c) {return std::tolower(c); }) | std::ranges::to<std::string>();

    static const std::vector OPTIONAL_SERVICES = {
        std::pair{ SensorOptionalServices::BATTERY, BATTERY_SERVICE_UUID_STR },
        std::pair{ SensorOptionalServices::DEBUG, DEBUG_SERVICE_UUID_STR }
    };
    ///////////////////////////////////////////////////////////////////////////////////////////////////////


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
        m_sensor_responses{},
        m_optional_services{}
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
        if (m_thread_running.load()) {
            return;
        }
        if (m_sensor_thread.joinable()) {
            // The sensor was disconnected
            m_sensor_thread.join(); // Stop previous thread
        }
        m_sensor_thread = std::jthread{ [this, _adapter](std::stop_token _tok) {
            m_thread_running.store(true);
            m_thread_running.notify_all();
            this->SensorThread(_adapter, _tok);
            m_is_connected.store(false);
            m_optional_services.clear();
            m_handle = std::nullopt;
            DrainCommandBuffer();
            DrainResponseBuffer();
            m_thread_running.store(false);
            m_from_sensor_cv.notify_all();
        } };
        m_thread_running.wait(false);
    }

    void Sensor::Start() {
        auto adapters = SimpleBLE::Adapter::get_adapters();
        if (adapters.empty()) {
            std::println(std::cout, "[BLUETOOTH] Enabled bluetooth");
            return;
        }
        Start(adapters.front());
    }

    void Sensor::Stop() {
        if (!m_sensor_thread.joinable()) {
            return;
        }
        m_sensor_thread.get_stop_source().request_stop();
        m_to_sensor_cv.notify_all();

        if (!m_thread_running.load()) {
            m_sensor_thread.join();
            return;
        }

        const auto WAIT_TIMEOUT = std::chrono::milliseconds{ 1000 };
        auto wait_end = std::chrono::high_resolution_clock::now() + WAIT_TIMEOUT;

        std::unique_lock<std::mutex> _lk{ m_from_sensor_mux };
        m_from_sensor_cv.wait_until(_lk, wait_end, [this]() {return !m_thread_running.load(); });

        auto now = std::chrono::high_resolution_clock::now();

        if (now >= wait_end && m_thread_running.load()) {
            // Kill it with fire
            std::exit(0);
        }
        else {
            m_sensor_thread.join();
        }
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

        auto begin = std::chrono::high_resolution_clock::now();
        m_handle.value()
            .set_callback_on_connected([begin]() {
                auto now = std::chrono::high_resolution_clock::now();
                auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - begin).count();
                std::println(std::cout, "[BLUETOOTH] connect() callback: elapsed {} ms", elapsed);
            });

        std::println(std::cout, "[BLUETOOTH] Connecting to sensor");
        while (true) {
            try {
                std::atomic_bool fut_completed{};

                auto fut = std::async(std::launch::async, [this, &fut_completed]() {
                    std::exception_ptr eptr{};
                    try {
                        m_handle.value().connect();
                    }
                    catch (std::exception const& _e) {
                        eptr = std::current_exception();
                    }
                    
                    std::unique_lock<std::mutex> _lk{m_to_sensor_mux};
                    m_to_sensor_cv.notify_all();
                    fut_completed.store(true);

                    if (eptr) {
                        std::rethrow_exception(eptr);
                    }
                });

                std::unique_lock<std::mutex> _lk{ m_to_sensor_mux };
                m_to_sensor_cv.wait(_lk, [_tok, &fut_completed]() { return _tok.stop_requested() ||
                    fut_completed.load(); });
                if (_tok.stop_requested()) {
                    std::println(std::cout, "[BLUETOOTH] Quit");
                    return;
                }
                fut.wait();
                fut.get();
                break;
            } catch (std::exception const& _e) {
                std::println(std::cout, "[BLUETOOTH] Caught exception while connecting: {}", _e.what());
                std::println(std::cout, "[BLUETOOTH] Quit");
                return;
            }
        }

        auto maybe_service = m_handle.value().services() | 
            std::views::filter([](SimpleBLE::Service _service) {
                return _service.uuid() == ENV_SERVICE_UUID_STR;
            }) | std::ranges::to<std::vector>();
        if (maybe_service.empty()) {
            std::println(std::cout, "[BLUETOOTH] Env. sensing service not found");
            return;
        }
        std::println(std::cout, "[BLUETOOTH] Connected");

        for (auto& service : m_handle.value().services()) {
            std::println(std::cout,     "[BLUETOOTH] Service {}", service.uuid());
            for (auto& _char : service.characteristics()) {
                std::println(std::cout, "            Char: {}", _char.uuid());
                auto capabilities = _char.capabilities();
                for (auto idx = 0; idx < capabilities.size(); idx++) {
                    std::println(std::cout, "            Capability {} : {}", idx, capabilities[idx]);
                }
                auto descriptors = _char.descriptors();
                for(auto idx = 0; idx < descriptors.size(); idx++) {
                    std::println(std::cout, "            Descriptor {} : {}", idx, descriptors[idx].uuid());
                }
            }
        }

        AddOptionalServices();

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
                    PushResponse({ .type = SensorResponseType::GENERIC_ERROR });
                }
            }
        }

        if (m_is_connected.load() && m_handle.value().is_connected()) {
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
                    PerformRead<int16_t>(ENV_SERVICE_UUID_STR, TEMP_CHAR_UUID_STR, SensorResponseType::TEMP_VALUE);
                    break;
                case SensorCommandType::READ_HUM:
                    PerformRead<uint16_t>(ENV_SERVICE_UUID_STR, HUM_CHAR_UUID_STR, SensorResponseType::HUM_VALUE);
                    break;
                case SensorCommandType::GET_TEMP_NOTIFY_ENABLE:
                    PerformReadNotifyEnable(ENV_SERVICE_UUID_STR, TEMP_CHAR_UUID_STR, SensorResponseType::GET_TEMP_NOTIFY_RESPONSE);
                    break;
                case SensorCommandType::GET_HUM_NOTIFY_ENABLE:
                    PerformReadNotifyEnable(ENV_SERVICE_UUID_STR, HUM_CHAR_UUID_STR, SensorResponseType::GET_HUM_NOTIFY_RESPONSE);
                    break;
                case SensorCommandType::SET_TEMP_NOTIFY_ENABLE:
                    PerformSetEnableNotify<int16_t>(ENV_SERVICE_UUID_STR, TEMP_CHAR_UUID_STR, 
                        (bool)cmd.data,
                        SensorResponseType::SET_TEMP_NOTIFY_RESPONSE,
                        SensorResponseType::TEMP_NOTIFY);
                    break;
                case SensorCommandType::SET_HUM_NOTIFY_ENABLE:
                    PerformSetEnableNotify<uint16_t>(ENV_SERVICE_UUID_STR, HUM_CHAR_UUID_STR,
                        (bool)cmd.data,
                        SensorResponseType::SET_HUM_NOTIFY_RESPONSE,
                        SensorResponseType::HUM_NOTIFY);
                    break;
                default: {
                    ProcessOptionalServiceCommand(cmd);
                } break;
                }
            }
            _lk.lock();
        }
    }

    void Sensor::ProcessOptionalServiceCommand(SensorCommand _cmd) {
        switch (_cmd.type)
        {
        case SensorCommandType::READ_IS_PLUGGED:
        case SensorCommandType::READ_BATTERY_LEVEL:
        case SensorCommandType::GET_PLUGGED_NOTIFY_ENABLE:
        case SensorCommandType::GET_BATTERY_NOTIFY_ENABLE:
        case SensorCommandType::SET_PLUGGED_NOTIFY_ENABLE:
        case SensorCommandType::SET_BATTERY_NOTIFY_ENABLE:
            if (!HasOptionalService(SensorOptionalServices::BATTERY)) {
                PushResponse({ .type = SensorResponseType::SERVICE_UNAVAILABLE });
                return;
            }
            break;
        case SensorCommandType::GET_UART_ENABLE:
        case SensorCommandType::SET_UART_ENABLE:
        case SensorCommandType::GET_DEEP_SLEEP_DISABLE:
        case SensorCommandType::SET_DEEP_SLEEP_DISABLE:
            if (!HasOptionalService(SensorOptionalServices::DEBUG)) {
                PushResponse({ .type = SensorResponseType::SERVICE_UNAVAILABLE });
                return;
            }
            break;
        default:
            PushResponse({ .type = SensorResponseType::INVALID_COMMAND });
            return;
        }
        
        /*
        GET_UART_ENABLE,
        SET_UART_ENABLE,
        GET_DEEP_SLEEP_DISABLE,
        SET_DEEP_SLEEP_DISABLE
        */

        switch (_cmd.type)
        {
        case SensorCommandType::READ_IS_PLUGGED:
            PerformRead<uint8_t>(BATTERY_SERVICE_UUID_STR, BATTERY_PLUGGED_UUID_STR, SensorResponseType::IS_PLUGGED_RESPONSE);
            break;
        case SensorCommandType::READ_BATTERY_LEVEL:
            PerformRead<uint16_t>(BATTERY_SERVICE_UUID_STR, BATTERY_LEVEL_UUID_STR, SensorResponseType::BATTERY_RESPONSE);
            break;
        case SensorCommandType::GET_PLUGGED_NOTIFY_ENABLE:
            PerformReadNotifyEnable(BATTERY_SERVICE_UUID_STR, BATTERY_PLUGGED_UUID_STR, SensorResponseType::GET_PLUGGED_NOTIFY_RESPONSE);
            break;
        case SensorCommandType::GET_BATTERY_NOTIFY_ENABLE:
            PerformReadNotifyEnable(BATTERY_SERVICE_UUID_STR, BATTERY_LEVEL_UUID_STR, SensorResponseType::GET_BATTERY_NOTIFY_RESPONSE);
            break;
        case SensorCommandType::SET_PLUGGED_NOTIFY_ENABLE:
            PerformSetEnableNotify<uint8_t>(BATTERY_SERVICE_UUID_STR, BATTERY_PLUGGED_UUID_STR,
                (bool)_cmd.data,
                SensorResponseType::SET_PLUGGED_NOTIFY_RESPONSE,
                SensorResponseType::IS_PLUGGED_NOTIFY);
            break;
        case SensorCommandType::SET_BATTERY_NOTIFY_ENABLE:
            PerformSetEnableNotify<uint16_t>(BATTERY_SERVICE_UUID_STR, BATTERY_LEVEL_UUID_STR,
                (bool)_cmd.data,
                SensorResponseType::SET_BATTERY_NOTIFY_RESPONSE,
                SensorResponseType::BATTERY_NOTIFY);
            break;
        case SensorCommandType::GET_UART_ENABLE:
            PerformRead<uint8_t>(DEBUG_SERVICE_UUID_STR, DEBUG_UART_ENABLE_UUID_STR, SensorResponseType::GET_UART_ENABLE_RESPONSE);
            break;
        case SensorCommandType::SET_UART_ENABLE:
            PerformWrite(DEBUG_SERVICE_UUID_STR, DEBUG_UART_ENABLE_UUID_STR, (bool)_cmd.data, SensorResponseType::SET_UART_ENABLE_RESPONSE);
            break;
        case SensorCommandType::GET_DEEP_SLEEP_DISABLE:
            PerformRead<uint8_t>(DEBUG_SERVICE_UUID_STR, DEBUG_DEEP_SLEEP_DISABLE_UUID_STR, SensorResponseType::GET_DEEP_SLEEP_DISABLE_RESPONSE);
            break;
        case SensorCommandType::SET_DEEP_SLEEP_DISABLE:
            PerformWrite(DEBUG_SERVICE_UUID_STR, DEBUG_DEEP_SLEEP_DISABLE_UUID_STR, (bool)_cmd.data, SensorResponseType::SET_DEEP_SLEEP_DISABLE_RESPONSE);
            break;
        default:
            break;
        }
    }

    template <typename Ty>
    void Sensor::PerformRead(std::string const& _service_uuid,
        std::string const& _char_uuid,
        SensorResponseType _response) {
        auto response = m_handle.value().read(_service_uuid, _char_uuid);
        if constexpr (sizeof(Ty) == 2) {
            auto temp = (int32_t)((Ty)response[0] | ((Ty)response[1] << 8));
            PushResponse({ .type = _response, .data = (uint32_t)temp });
        }
        else if constexpr (sizeof(Ty) == 1) {
            auto temp = (int32_t)((Ty)response[0]);
            PushResponse({ .type = _response, .data = (uint32_t)temp });
        }
    }

    void Sensor::PerformReadNotifyEnable(std::string const& _service_uuid,
        std::string const& _char_uuid,
        SensorResponseType _response) {
        auto response = m_handle.value().read(_service_uuid, _char_uuid, CLIENT_CHAR_CONFIG_UUID_STR);
        auto enable = (uint32_t)response[0] & 1;
        PushResponse({ .type = _response, .data = (uint32_t)enable });
    }

    template <typename Ty>
    void Sensor::PerformSetEnableNotify(std::string const& _service_uuid,
        std::string const& _char_uuid,
        bool _enable,
        SensorResponseType _response,
        SensorResponseType _notify_type) {
        if (!_enable) {
            m_handle.value().unsubscribe(_service_uuid, _char_uuid);
        }
        else {
            m_handle.value().notify(_service_uuid, _char_uuid, [this, _notify_type](auto _payload) {
                if constexpr (sizeof(Ty) == 2) {
                    auto value = (int32_t)((Ty)_payload[0] | ((Ty)_payload[1] << 8));
                    PushResponse({ .type = _notify_type, .data = (uint32_t)value });
                }
                else if constexpr(sizeof(Ty) == 1) {
                    auto value = (int32_t)((Ty)_payload[0]);
                    PushResponse({ .type = _notify_type, .data = (uint32_t)value });
                }
            });
        }
        PushResponse(SensorResponse{ .type = _response, .data = 0x1 });
    }

    template <typename Ty>
    void Sensor::PerformWrite(std::string const& _service_uuid,
        std::string const& _char_uuid,
        Ty _data,
        SensorResponseType _response) {
        SimpleBLE::ByteArray data_bytes{};
        data_bytes.reserve(sizeof(Ty));
        auto data_ptr = std::bit_cast<const uint8_t*>(&_data);
        for (size_t curr_byte = 0; curr_byte < sizeof(Ty); curr_byte++) {
            data_bytes.push_back(data_ptr[curr_byte]);
        }
        m_handle.value().write_request(_service_uuid, _char_uuid, data_bytes);
        PushResponse({ .type = _response, .data = 0x1 });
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

    void Sensor::DrainCommandBuffer() {
        std::unique_lock<std::mutex> _lk{ m_to_sensor_mux };
        m_sensor_cmds.clear();
    }

    void Sensor::DrainResponseBuffer() {
        std::unique_lock<std::mutex> _lk{ m_from_sensor_mux };
        m_sensor_responses.clear();
    }

    bool Sensor::HasOptionalService(SensorOptionalServices _service) {
        if (!m_is_connected.load()) {
            return false;
        }

        std::unique_lock _lk{ m_access_mux };
        return std::find(m_optional_services.cbegin(), m_optional_services.cend(),
            _service) != m_optional_services.cend();
    }

    void Sensor::AddOptionalServices() {
        auto services = m_handle.value().services();
        std::unique_lock _lk{ m_access_mux };

        for (auto const& [opt_service, opt_uuid] : OPTIONAL_SERVICES) {
            auto has_service = std::find_if(services.cbegin(), services.cend(),
                [&opt_uuid](SimpleBLE::Service _service) { return _service.uuid() == opt_uuid; }) !=
                services.cend();
            if (has_service) {
                m_optional_services.push_back(opt_service);
            }
        }

        std::println(std::cout, "[BLUETOOTH] Optional service list begin");
        for (auto [index, service] : std::views::enumerate(m_optional_services)) {
            std::println(std::cout, "            {}: {}", index, magic_enum::enum_name(service));
        }
        std::println(std::cout, "[BLUETOOTH] Optional service list end");
    }

    Sensor::~Sensor() {
        Stop();
    }
}