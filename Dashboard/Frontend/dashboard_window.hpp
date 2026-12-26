#pragma once

#include <expected>
#include <string>
#include <memory>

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

	private :
		Dashboard();

		Dashboard(Dashboard const&) = delete;
		Dashboard& operator=(Dashboard const&) = delete;

		void ShowSensorInfo();
		void ShowData();

	private :
		std::unique_ptr<backend::Sensor> m_sensor;
		SDL_Window*                      m_win;
		SDL_GLContext                    m_ctx;
		double                           m_temp;
		double                           m_hum;
	};
}