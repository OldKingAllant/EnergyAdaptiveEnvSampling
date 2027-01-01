#pragma once

#include <cstdint>
#include <string>
#include <expected>
#include <thread>
#include <atomic>
#include <memory>
#include <mutex>
#include <optional>
#include <condition_variable>
#include <deque>
#include <chrono>

#include <simpleble/Adapter.h>
#include <simpleble/Peripheral.h>

namespace backend {
    enum class SensorError {
        BLUETOOTH_OFF,
        BLUETOOTH_NO_ADAPTERS,
        NOT_CONNECTED,
        TIMEOUT,
        SERVICE_UNAVAILABLE
    };

    enum class SensorCommandType {
        READ_TEMP,
        READ_HUM,
        GET_TEMP_NOTIFY_ENABLE,
        GET_HUM_NOTIFY_ENABLE,
        SET_TEMP_NOTIFY_ENABLE,
        SET_HUM_NOTIFY_ENABLE,
        READ_IS_PLUGGED,
        READ_BATTERY_LEVEL,
        GET_PLUGGED_NOTIFY_ENABLE,
        GET_BATTERY_NOTIFY_ENABLE,
        SET_PLUGGED_NOTIFY_ENABLE,
        SET_BATTERY_NOTIFY_ENABLE,
        GET_UART_ENABLE,
        SET_UART_ENABLE,
        GET_DEEP_SLEEP_DISABLE,
        SET_DEEP_SLEEP_DISABLE
    };

    struct SensorCommand {
        SensorCommandType type;
        uint32_t          data;
    };

    enum class SensorResponseType {
        TEMP_VALUE,
        HUM_VALUE,
        GET_TEMP_NOTIFY_RESPONSE,
        GET_HUM_NOTIFY_RESPONSE,
        SET_TEMP_NOTIFY_RESPONSE,
        SET_HUM_NOTIFY_RESPONSE,
        TEMP_NOTIFY,
        HUM_NOTIFY,
        IS_PLUGGED_RESPONSE,
        IS_PLUGGED_NOTIFY,
        BATTERY_RESPONSE,
        BATTERY_NOTIFY,
        GET_PLUGGED_NOTIFY_RESPONSE,
        SET_PLUGGED_NOTIFY_RESPONSE,
        GET_BATTERY_NOTIFY_RESPONSE,
        SET_BATTERY_NOTIFY_RESPONSE,
        GET_UART_ENABLE_RESPONSE,
        SET_UART_ENABLE_RESPONSE,
        GET_DEEP_SLEEP_DISABLE_RESPONSE,
        SET_DEEP_SLEEP_DISABLE_RESPONSE,
        INVALID_COMMAND,
        SERVICE_UNAVAILABLE,
        GENERIC_ERROR
    };

    struct SensorResponse {
        SensorResponseType type;
        uint32_t           data;
    };

    enum class SensorOptionalServices {
        BATTERY,
        DEBUG
    };

    class Sensor {
    public :
        static std::expected<std::unique_ptr<Sensor>, SensorError> CreateSensor(std::string const& _name);

        Sensor(Sensor&& _other) = delete;
        Sensor& operator=(Sensor&& _other) = delete;

        void Start(SimpleBLE::Adapter& _adapter);
        void Start();
        void Stop();

        bool IsConnected() const {
            return m_is_connected.load();
        }

        bool IsRunning() const {
            return m_thread_running.load();
        }

        std::optional<SensorError> PushCommand(SensorCommand _cmd);
        std::expected<SensorResponse, SensorError> AwaitResponse(size_t _ms);
        std::expected<std::optional<SensorResponse>, SensorError> GetResponseNonblocking();

        bool HasOptionalService(SensorOptionalServices _service);

        ~Sensor();

        Sensor(std::string const& _name);

        std::string const& GetName() {
            return m_sensor_name;
        }

    private :
        Sensor(Sensor const&) = delete;
        Sensor& operator=(Sensor const&) = delete;

        void SensorThread(SimpleBLE::Adapter _adapter, std::stop_token _tok);
        void ProcessCommands();
        void ProcessOptionalServiceCommand(SensorCommand _cmd);

        template <typename Ty>
        void PerformRead(std::string const& _service_uuid, 
            std::string const& _char_uuid, 
            SensorResponseType _response);

        void PerformReadNotifyEnable(std::string const& _service_uuid,
            std::string const& _char_uuid,
            SensorResponseType _response);

        template <typename Ty>
        void PerformSetEnableNotify(std::string const& _service_uuid,
            std::string const& _char_uuid,
            bool _enable,
            SensorResponseType _response,
            SensorResponseType _notify_type);

        template <typename Ty>
        void PerformWrite(std::string const& _service_uuid,
            std::string const& _char_uuid,
            Ty _data,
            SensorResponseType _response);

        void PushResponse(SensorResponse _response);

        void AddOptionalServices();

        /// <summary>
        /// To be called when the sensor is disconnected
        /// </summary>
        
        void DrainCommandBuffer();
        void DrainResponseBuffer();

    private :
        std::string                           m_sensor_name;
        std::jthread                          m_sensor_thread;
        std::atomic_bool                      m_thread_running;
        std::atomic_bool                      m_is_connected;
        std::mutex                            m_access_mux;
        std::optional<SimpleBLE::Peripheral>  m_handle;
        std::condition_variable               m_to_sensor_cv;
        std::condition_variable               m_from_sensor_cv;
        std::mutex                            m_to_sensor_mux;
        std::mutex                            m_from_sensor_mux;
        std::deque<SensorCommand>             m_sensor_cmds;
        std::deque<SensorResponse>            m_sensor_responses;
        std::vector<SensorOptionalServices>   m_optional_services;
    };
}