#pragma once

#include <expected>
#include <string>
#include <memory>
#include <list>
#include <optional>

#include "dashboard_backend.hpp"

#include <SDL3/SDL.h>

namespace frontend {
	class Dashboard {
	public :
		static std::expected<Dashboard, std::string> CreateDashboard(std::unique_ptr<backend::Sensor>&& _sensor, 
			std::string const& _window_name);

		Dashboard(Dashboard&& _other);
		Dashboard& operator=(Dashboard&& _other) noexcept;

		void DashboardLoop();

		~Dashboard();

		static constexpr size_t MAX_LOG_SIZE = 1024;
		static constexpr size_t MIN_SHOWN_LOGS = 10;

	private :
		Dashboard();

		Dashboard(Dashboard const&) = delete;
		Dashboard& operator=(Dashboard const&) = delete;

		void ProcessResponses();

		void ShowSensorInfo();
		void ShowData();
		void ShowLog();
		void ShowBattery();
		void ShowDebug();

	private :
		struct BatteryData {
			bool                plugged;
			double              curr_level;
			bool                plugged_notify;
			bool                level_notify;
			std::vector<double> level_hist;
		};

		struct DebugData {
			bool enable_uart;
			bool disable_deep_sleep;
		};

		std::unique_ptr<backend::Sensor> m_sensor;
		SDL_Window*                      m_win;
		SDL_GLContext                    m_ctx;
		double                           m_temp;
		double                           m_hum;
		bool                             m_temp_notify;
		bool                             m_hum_notify;
		std::list<std::string>           m_log;
		std::vector<double>              m_temp_hist;
		std::vector<double>              m_hum_hist;
		bool                             m_log_follow_cursor;
		std::optional<BatteryData>       m_battery_data;
		std::optional<DebugData>         m_debug_data;
		bool                             m_was_connected;
	};
}