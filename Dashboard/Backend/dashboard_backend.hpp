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
        TIMEOUT
    };

    enum class SensorCommandType {
        READ_TEMP,
        READ_HUM,
        GET_TEMP_NOTIFY_ENABLE,
        GET_HUM_NOTIFY_ENABLE,
        SET_TEMP_NOTIFY_ENABLE,
        SET_HUM_NOTIFY_ENABLE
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
        INVALID_COMMAND
    };

    struct SensorResponse {
        SensorResponseType type;
        uint32_t           data;
    };

    class Sensor {
    public :
        static std::expected<std::unique_ptr<Sensor>, SensorError> CreateSensor(std::string const& _name);

        Sensor(Sensor&& _other) = delete;
        Sensor& operator=(Sensor&& _other) = delete;

        void Start(SimpleBLE::Adapter& _adapter);
        void Stop();

        bool IsConnected() const {
            return m_is_connected.load();
        }

        bool IsRunning() const {
            return m_sensor_thread.joinable();
        }

        std::optional<SensorError> PushCommand(SensorCommand _cmd);
        std::expected<SensorResponse, SensorError> AwaitResponse(size_t _ms);
        std::expected<std::optional<SensorResponse>, SensorError> GetResponseNonblocking();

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

        void ReadTemp();
        void ReadHum();

        void GetTempNotifyEnable();
        void GetHumNotifyEnable();

        void SetTempNotifyEnable(bool _enable);
        void SetHumNotifyEnable(bool _enable);

        void PushResponse(SensorResponse _response);

    private :
        std::string                          m_sensor_name;
        std::jthread                         m_sensor_thread;
        std::atomic_bool                     m_is_connected;
        std::mutex                           m_access_mux;
        std::optional<SimpleBLE::Peripheral> m_handle;
        std::condition_variable              m_to_sensor_cv;
        std::condition_variable              m_from_sensor_cv;
        std::mutex                           m_to_sensor_mux;
        std::mutex                           m_from_sensor_mux;
        std::deque<SensorCommand>            m_sensor_cmds;
        std::deque<SensorResponse>           m_sensor_responses;
    };
}