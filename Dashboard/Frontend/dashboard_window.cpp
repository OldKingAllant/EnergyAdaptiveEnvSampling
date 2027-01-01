#include "dashboard_window.hpp"

#include <glad/gl.h>
#include <SDL3/SDL.h>

#include <imgui.h>
#include <imgui_internal.h>
#include <backends/imgui_impl_sdl3.h>
#include <backends/imgui_impl_opengl3.h>
#include <misc/cpp/imgui_stdlib.h>

#include <implot.h>

#include <ranges>
#include <numeric>
#include <algorithm>

namespace frontend {
	static void DebugCallback(GLenum source,
		GLenum type,
		GLuint id,
		GLenum severity,
		GLsizei length,
		const GLchar* message,
		const void* userParam) {
		std::string msg{ message, (size_t)length };
		std::println(std::cout, "[OPENGL] {}", msg);
	}

	static void EnableDbgOutput() {
		glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
		glEnable(GL_DEBUG_OUTPUT);
		glDebugMessageControl(
			GL_DONT_CARE, GL_DONT_CARE,
			GL_DEBUG_SEVERITY_LOW,
			0, nullptr, GL_FALSE);
		glDebugMessageControl(
			GL_DONT_CARE, GL_DONT_CARE,
			GL_DEBUG_SEVERITY_NOTIFICATION,
			0, nullptr, GL_FALSE);

		glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE,
			GL_DEBUG_SEVERITY_MEDIUM,
			0, nullptr, GL_TRUE);
		glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE,
			GL_DEBUG_SEVERITY_HIGH,
			0, nullptr, GL_TRUE);

		glDebugMessageCallback(DebugCallback, nullptr);
	}

	std::expected<Dashboard, std::string> Dashboard::CreateDashboard(std::unique_ptr<backend::Sensor>&& _sensor, 
		std::string const& _window_name) {
		if (!SDL_Init(SDL_INIT_VIDEO)) {
			SDL_Quit();
			return std::unexpected{ std::string{ SDL_GetError() } };
		}

		SDL_Window* win = SDL_CreateWindow(_window_name.c_str(), 1200, 800, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);
		if (nullptr == win) {
			return std::unexpected{ std::string{ SDL_GetError() } };
		}

		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);
		SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

		SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG | SDL_GL_CONTEXT_DEBUG_FLAG);

		SDL_GLContext ctx = SDL_GL_CreateContext(win);
		if (nullptr == ctx) {
			return std::unexpected{ std::string{ SDL_GetError() } };
		}

		SDL_GL_MakeCurrent(win, ctx);

		if (0 == gladLoadGL(SDL_GL_GetProcAddress)) {
			return std::unexpected{ "GLAD load failed" };
		}

		EnableDbgOutput();

		if (nullptr == ImGui::CreateContext()) {
			return std::unexpected{ "ImGui init failed" };
		}

		ImGui::GetIO().ConfigFlags = ImGuiConfigFlags_DockingEnable | ImGuiConfigFlags_ViewportsEnable;

		if (nullptr == ImPlot::CreateContext()) {
			return std::unexpected{ "ImPlot init failed" };
		}

		ImGui_ImplSDL3_InitForOpenGL(win, ctx);
		ImGui_ImplOpenGL3_Init("#version 460");

		Dashboard dsb{};
		dsb.m_sensor = std::move(_sensor);
		dsb.m_ctx = ctx;
		dsb.m_win = win;

		return dsb;
	}

	Dashboard::Dashboard(Dashboard&& _other) :
		m_sensor{std::move(_other.m_sensor)},
		m_win{_other.m_win},
		m_ctx{_other.m_ctx},
		m_temp{_other.m_temp},
		m_hum{_other.m_hum},
		m_temp_notify{_other.m_temp_notify},
		m_hum_notify{_other.m_hum_notify},
		m_log{std::move(_other.m_log)},
		m_temp_hist{std::move(_other.m_temp_hist)},
		m_hum_hist{std::move(_other.m_hum_hist)},
		m_log_follow_cursor{_other.m_log_follow_cursor},
		m_battery_data{std::move(_other.m_battery_data)},
		m_debug_data{std::move(_other.m_debug_data)},
		m_was_connected{_other.m_was_connected}
	{
		_other.m_win = nullptr;
		_other.m_sensor = nullptr;
		_other.m_ctx = nullptr;
		_other.m_was_connected = false;
	}

	Dashboard::Dashboard() :
		m_sensor{},
		m_win{nullptr},
		m_ctx{nullptr},
		m_temp{},
		m_hum{},
		m_temp_notify{},
		m_hum_notify{},
		m_log{},
		m_temp_hist{},
		m_hum_hist{},
		m_log_follow_cursor{true},
		m_battery_data{std::nullopt},
		m_debug_data{std::nullopt},
		m_was_connected{false}
	{ }

	Dashboard& Dashboard::operator=(Dashboard&& _other) noexcept {
		m_sensor = std::move(_other.m_sensor);
		m_win = _other.m_win;
		m_ctx = _other.m_ctx;
		m_temp = _other.m_temp;
		m_hum = _other.m_hum;
		m_temp_notify = _other.m_temp_notify;
		m_hum_notify = _other.m_hum_notify;
		m_log = std::move(_other.m_log);
		m_temp_hist = std::move(_other.m_temp_hist);
		m_hum_hist = std::move(_other.m_hum_hist);
		m_log_follow_cursor = _other.m_log_follow_cursor;
		m_battery_data = std::move(_other.m_battery_data);
		m_debug_data = std::move(_other.m_debug_data);
		m_was_connected = _other.m_was_connected;
		_other.m_win = nullptr;
		_other.m_ctx = nullptr;
		_other.m_was_connected = false;
		return *this;
	}

	void Dashboard::DashboardLoop() {
		bool quit = false;

		while (!quit) {
			SDL_Event ev{};
			while (SDL_PollEvent(&ev)) {
				ImGui_ImplSDL3_ProcessEvent(&ev);
				switch (ev.type)
				{
				case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
				case SDL_EVENT_QUIT:
					quit = true;
					break;
				default:
					break;
				}
			}

			if (quit) {
				break;
			}

			glClearColor(.0f, .0f, .0f, 1.f);
			glClear(GL_COLOR_BUFFER_BIT);

			ImGui_ImplOpenGL3_NewFrame();
			ImGui_ImplSDL3_NewFrame();
			ImGui::NewFrame();

			const ImGuiViewport* viewport = ImGui::GetMainViewport();
			ImGuiID dockspace_id = ImGui::DockSpaceOverViewport();

			if (m_sensor->IsConnected()) {
				if (!m_was_connected) {
					m_log.push_back("Connected!");
				}

				ProcessResponses();

				if (m_sensor->HasOptionalService(backend::SensorOptionalServices::BATTERY)) {
					if (!m_was_connected) {
						m_battery_data = BatteryData{};
						m_sensor->PushCommand({ .type = backend::SensorCommandType::SET_PLUGGED_NOTIFY_ENABLE, .data = 0x1 });
						m_sensor->PushCommand({ .type = backend::SensorCommandType::GET_PLUGGED_NOTIFY_ENABLE });
						m_sensor->PushCommand({ .type = backend::SensorCommandType::READ_IS_PLUGGED });
					}
					ImGui::SetNextWindowDockID(dockspace_id);
					ShowBattery();
				}

				if (m_sensor->HasOptionalService(backend::SensorOptionalServices::DEBUG)) {
					if (!m_was_connected) {
						m_debug_data = DebugData{};
						m_sensor->PushCommand({ .type = backend::SensorCommandType::GET_UART_ENABLE });
						m_sensor->PushCommand({ .type = backend::SensorCommandType::GET_DEEP_SLEEP_DISABLE });
					}
					ImGui::SetNextWindowDockID(dockspace_id);
					ShowDebug();
				}

				ImGui::SetNextWindowDockID(dockspace_id);

				if (ImGui::Begin("Dashboard", nullptr, ImGuiWindowFlags_NoMove)) {
					ShowSensorInfo();
					ShowData();
					ShowLog();
				}
				ImGui::End();

				m_was_connected = true;
			}
			else {
				ImGui::SetNextWindowDockID(dockspace_id);

				if (ImGui::Begin("Not connected", nullptr, ImGuiWindowFlags_NoMove)) {
					if (m_was_connected) {
						m_log.push_back("Disconnected");
					}

					if (!m_sensor->IsRunning()) {
						m_log.push_back("Restarting sensor thread");
						m_sensor->Start();
					}
					ImGui::Text("Not connected");
					ImGui::SameLine();
					constexpr auto CIRCLE_RADIUS = 10.f;
					const auto curr_pos = ImGui::GetCursorScreenPos();
					const auto circle_pos = ImVec2(curr_pos.x + CIRCLE_RADIUS, curr_pos.y + ImGui::GetTextLineHeightWithSpacing() / 2.f);
					ImGui::GetWindowDrawList()->AddCircleFilled(circle_pos, CIRCLE_RADIUS, IM_COL32(255.f, 50.f, 50.0f, 255.f));
					ImGui::Dummy(ImVec2(CIRCLE_RADIUS * 2.f, CIRCLE_RADIUS * 2.f));
					// Explicitly set them to false.
					// No need to request them when (and if)
					// the sensor reconnects, they are already
					// set to FALSE on the peripheral side
					// when a connection is established
					m_temp_notify = false;
					m_hum_notify = false;

					m_battery_data = std::nullopt;
					m_debug_data = std::nullopt;

					m_was_connected = false;
					ShowLog();
				}
				ImGui::End();
			}

			ImGui::Render();
			ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

			auto& io = ImGui::GetIO();

			if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
				ImGui::UpdatePlatformWindows();
				ImGui::RenderPlatformWindowsDefault();

				SDL_GL_MakeCurrent(m_win, m_ctx);
			}

			SDL_GL_SwapWindow(m_win);
		}
	}

	void Dashboard::ShowSensorInfo() {
		auto const& sensor_name = m_sensor->GetName();
		ImGui::Text("Sensor name: %s", sensor_name.c_str());
		ImGui::SameLine();

		constexpr auto CIRCLE_RADIUS = 10.f;
		const auto curr_pos = ImGui::GetCursorScreenPos();
		const auto circle_pos = ImVec2(curr_pos.x + CIRCLE_RADIUS, curr_pos.y + ImGui::GetTextLineHeightWithSpacing() / 2.f);
		ImGui::GetWindowDrawList()->AddCircleFilled(circle_pos, CIRCLE_RADIUS, IM_COL32(10.f, 255.f, 10.0f, 255.f));
		ImGui::Dummy(ImVec2(CIRCLE_RADIUS * 2.f, CIRCLE_RADIUS * 2.f));
	}

	void Dashboard::ProcessResponses() {
		do {
			auto maybe_response = m_sensor->GetResponseNonblocking();
			if (!maybe_response.has_value() && backend::SensorError::NOT_CONNECTED == maybe_response.error()) {
				return;
			}
			if (maybe_response.value().has_value()) {
				auto response = maybe_response.value().value();

				using ResponseType = backend::SensorResponseType;
				switch (response.type)
				{
				case ResponseType::TEMP_VALUE:
				case ResponseType::TEMP_NOTIFY:
					m_temp = (double)response.data / 10.0;
					m_log.push_back(std::format("Temperature updated: {} C", m_temp));
					m_temp_hist.push_back(m_temp);
					break;
				case ResponseType::HUM_VALUE:
				case ResponseType::HUM_NOTIFY:
					m_hum = (double)response.data / 10.0;
					m_log.push_back(std::format("Humidity updated: {}%", m_hum));
					m_hum_hist.push_back(m_hum);
					break;
				case ResponseType::GET_TEMP_NOTIFY_RESPONSE:
					m_temp_notify = (bool)response.data;
					m_log.push_back(std::format("Temperature notifications: {}", m_temp_notify));
					break;
				case ResponseType::GET_HUM_NOTIFY_RESPONSE:
					m_hum_notify = (bool)response.data;
					m_log.push_back(std::format("Humidity notifications: {}", m_hum_notify));
					break;
				case ResponseType::IS_PLUGGED_RESPONSE:
				case ResponseType::IS_PLUGGED_NOTIFY:
					m_battery_data.value().plugged = (bool)response.data;
					m_log.push_back(std::format("Is device plugged: {}", (bool)response.data));
					break;
				case ResponseType::BATTERY_NOTIFY:
				case ResponseType::BATTERY_RESPONSE:
					m_battery_data.value().curr_level = (double)response.data;
					m_battery_data.value().level_hist.push_back((double)response.data);
					m_log.push_back(std::format("Battery level: {} mV", (double)response.data));
					break;
				case ResponseType::GET_PLUGGED_NOTIFY_RESPONSE:
					m_battery_data.value().plugged_notify = (bool)response.data;
					m_log.push_back(std::format("Plugged notifications: {}", (bool)response.data));
					break;
				case ResponseType::GET_BATTERY_NOTIFY_RESPONSE:
					m_battery_data.value().level_notify = (bool)response.data;
					m_log.push_back(std::format("Battery notifications: {}", (bool)response.data));
					break;
				case ResponseType::GET_UART_ENABLE_RESPONSE:
					m_debug_data.value().enable_uart = (bool)response.data;
					m_log.push_back(std::format("UART enabled: {}", (bool)response.data));
					break;
				case ResponseType::GET_DEEP_SLEEP_DISABLE_RESPONSE:
					m_debug_data.value().disable_deep_sleep = (bool)response.data;
					m_log.push_back(std::format("Deep sleep disabled: {}", (bool)response.data));
					break;
				default:
					break;
				}
			}
			else {
				break;
			}
		} while (true);
	}

	void Dashboard::ShowData() {
		auto avg_temp = std::reduce(m_temp_hist.begin(), m_temp_hist.end()) / (m_temp_hist.empty() ? 1. : m_temp_hist.size());
		auto avg_hum = std::reduce(m_hum_hist.begin(), m_hum_hist.end())    / (m_hum_hist.empty() ? 1. : m_hum_hist.size());

		// Why can't we pass an empty range to minmax?
		auto [temp_min, temp_max] = m_temp_hist.empty() ? std::ranges::minmax_result{.0, .0} : std::ranges::minmax(m_temp_hist);
		auto [hum_min ,  hum_max] = m_hum_hist.empty() ? std::ranges::minmax_result{.0, .0} : std::ranges::minmax(m_hum_hist);

		ImGui::BeginTable("##data_and_config", 3, ImGuiTableFlags_None);

		ImGui::TableNextColumn();
		ImGui::Text("Temperature: %.1lf", m_temp);
		ImGui::TableNextColumn();

		ImGui::PushID("##temp_update_btn");
		if(ImGui::Button("Update")) {
			m_sensor->PushCommand({ .type = backend::SensorCommandType::READ_TEMP });
			m_log.push_back("Requesting temperature update");
		}
		ImGui::PopID();
		ImGui::TableNextColumn();
		ImGui::PushID("##temp_notify_chkbox");
		if(ImGui::Checkbox("Notify", &m_temp_notify)) {
			m_sensor->PushCommand({ .type = backend::SensorCommandType::SET_TEMP_NOTIFY_ENABLE, .data = (uint32_t)m_temp_notify });
			m_sensor->PushCommand({ .type = backend::SensorCommandType::GET_TEMP_NOTIFY_ENABLE });
			
			if (m_temp_notify) { m_log.push_back("Enabling temperature notify"); }
			else { m_log.push_back("Disabling temperature notify"); }
		}
		ImGui::PopID();

		ImGui::TableNextRow();
		ImGui::TableNextColumn();

		ImGui::Text("Humidity   : %.1lf%%", m_hum);
		ImGui::TableNextColumn();
		ImGui::PushID("##humidity_update_btn");
		if (ImGui::Button("Update")) {
			m_sensor->PushCommand({ .type = backend::SensorCommandType::READ_HUM });
			m_log.push_back("Requesting humidity update");
		}
		ImGui::PopID();
		ImGui::TableNextColumn();
		ImGui::PushID("##humidity_notify_chkbox");
		if (ImGui::Checkbox("Notify", &m_hum_notify)) {
			m_sensor->PushCommand({ .type = backend::SensorCommandType::SET_HUM_NOTIFY_ENABLE, .data = (uint32_t)m_hum_notify });
			m_sensor->PushCommand({ .type = backend::SensorCommandType::GET_HUM_NOTIFY_ENABLE });
			
			if (m_hum_notify) { m_log.push_back("Enabling humidity notify"); }
			else { m_log.push_back("Disabling humidity notify"); }
		}
		ImGui::PopID();

		ImGui::EndTable();

		ImGui::BeginTable("##statistics", 4, ImGuiTableFlags_Borders);

		ImGui::TableHeadersRow();
		ImGui::TableNextColumn();
		ImGui::Text("Variable");
		ImGui::TableNextColumn();
		ImGui::Text("Average");
		ImGui::TableNextColumn();
		ImGui::Text("Min");
		ImGui::TableNextColumn();
		ImGui::Text("Max");

		ImGui::TableNextRow();
		ImGui::TableNextColumn();
		ImGui::Text("Temperature");
		ImGui::TableNextColumn();
		ImGui::Text("%.1lf", avg_temp);
		ImGui::TableNextColumn();
		ImGui::Text("%.1lf", temp_min);
		ImGui::TableNextColumn();
		ImGui::Text("%.1lf", temp_max);

		ImGui::TableNextRow();
		ImGui::TableNextColumn();
		ImGui::Text("Humidity");
		ImGui::TableNextColumn();
		ImGui::Text("%.1lf%%", avg_hum);
		ImGui::TableNextColumn();
		ImGui::Text("%.1lf%%", hum_min);
		ImGui::TableNextColumn();
		ImGui::Text("%.1lf%%", hum_max);

		ImGui::EndTable();

		if (ImGui::CollapsingHeader("Plots")) {
			ImPlot::SetNextAxisLimits(ImAxis_Y1, -50., 50., ImPlotCond_Once);
			ImPlot::SetNextAxisLimits(ImAxis_X1, .0, 100., ImPlotCond_Once);
			if (ImPlot::BeginPlot("##temp")) {
				ImPlot::SetupAxes("Sample N", "°C");
				ImPlot::PlotStems("Temperature", m_temp_hist.data(), m_temp_hist.size(), .0f, 1.f, .0f, 
					{ImPlotProp_Marker, ImPlotMarker_Cross,
					ImPlotProp_LineColor, ImVec4(255.f, 255.f, .0f, 255.f),
					ImPlotProp_MarkerFillColor, ImVec4(255.f, 255.f, .0f, 255.f)});
				ImPlot::EndPlot();
			}

			ImPlot::SetNextAxisLimits(ImAxis_Y1, .0, 100., ImPlotCond_Once);
			ImPlot::SetNextAxisLimits(ImAxis_X1, .0, 100., ImPlotCond_Once);
			if (ImPlot::BeginPlot("##hum")) {
				ImPlot::SetupAxes("Sample N", "%");
				ImPlot::PlotStems("Humidity", m_hum_hist.data(), m_hum_hist.size(), .0f, 1.f, .0f,
					{ ImPlotProp_Marker, ImPlotMarker_Circle,
					ImPlotProp_LineColor, ImVec4(50.0f, 50.0f, 255.f, 255.f),
					ImPlotProp_MarkerFillColor, ImVec4(50.0f, 50.0f, 255.f, 255.f) });
				ImPlot::EndPlot();
			}

		}
	}

	void Dashboard::ShowBattery() {
		if (!ImGui::Begin("Battery", nullptr, ImGuiWindowFlags_NoMove)) {
			ImGui::End();
			return;
		}

		ImGui::BeginTable("##battery_and_config", 3, ImGuiTableFlags_None);

		ImGui::TableNextColumn();
		ImGui::Text("Is device plugged: %s", m_battery_data.value().plugged ? "true" : "false");
		ImGui::TableNextColumn();

		ImGui::PushID("##plugged_update_btn");
		if (ImGui::Button("Update")) {
			m_sensor->PushCommand({ .type = backend::SensorCommandType::READ_IS_PLUGGED });
			m_log.push_back("Checking if device is plugged");
		}
		ImGui::PopID();
		ImGui::TableNextColumn();
		ImGui::PushID("##plugged_notify_chkbox");
		ImGui::BeginDisabled();
		if (ImGui::Checkbox("Notify", &m_battery_data.value().plugged_notify)) {}
		ImGui::EndDisabled();
		ImGui::PopID();

		ImGui::TableNextRow();
		ImGui::TableNextColumn();

		ImGui::Text("Battery level   : %.1lf mV", m_battery_data.value().curr_level);
		ImGui::TableNextColumn();
		ImGui::PushID("##level_update_btn");
		if (ImGui::Button("Update")) {
			m_sensor->PushCommand({ .type = backend::SensorCommandType::READ_BATTERY_LEVEL });
			m_log.push_back("Requesting battery level update");
		}
		ImGui::PopID();
		ImGui::TableNextColumn();
		ImGui::PushID("##battery_notify_chkbox");
		if (ImGui::Checkbox("Notify", &m_battery_data.value().level_notify)) {
			m_sensor->PushCommand({ .type = backend::SensorCommandType::SET_BATTERY_NOTIFY_ENABLE, 
				.data = (uint32_t)m_battery_data.value().level_notify });
			m_sensor->PushCommand({ .type = backend::SensorCommandType::GET_BATTERY_NOTIFY_ENABLE });

			if (m_battery_data.value().level_notify) { m_log.push_back("Enabling battery notify"); }
			else { m_log.push_back("Disabling battery notify"); }
		}
		ImGui::PopID();
		ImGui::EndTable();

		if (ImGui::CollapsingHeader("Battery level plot")) {
			ImPlot::SetNextAxisLimits(ImAxis_Y1, .0, 4000., ImPlotCond_Once);
			ImPlot::SetNextAxisLimits(ImAxis_X1, .0, 100., ImPlotCond_Once);
			if (ImPlot::BeginPlot("##battery")) {
				ImPlot::SetupAxes("Sample N", "mV");
				ImPlot::PlotStems("Battery level", m_battery_data.value().level_hist.data(), m_battery_data.value().level_hist.size(), .0f, 1.f, .0f,
					{ ImPlotProp_Marker, ImPlotMarker_Cross,
					ImPlotProp_LineColor, ImVec4(255.f, 255.f, .0f, 255.f),
					ImPlotProp_MarkerFillColor, ImVec4(255.f, 255.f, .0f, 255.f) });
				ImPlot::EndPlot();
			}
		}

		ShowLog();
		ImGui::End();
	}

	void Dashboard::ShowDebug() {
		if (!ImGui::Begin("Debug", nullptr, ImGuiWindowFlags_NoMove)) {
			ImGui::End();
			return;
		}

		ImGui::Text("Device debug configuration");
		if (ImGui::Checkbox("UART enable", &m_debug_data.value().enable_uart)) {
			m_sensor->PushCommand({ .type = backend::SensorCommandType::SET_UART_ENABLE, 
				.data = (uint32_t)m_debug_data.value().enable_uart });
			m_sensor->PushCommand({ .type = backend::SensorCommandType::GET_UART_ENABLE });
		}
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip)) {
			ImGui::SetTooltip("Enable UART output over serial (USB) (for now this setting does nothing)");
		}

		if (ImGui::Checkbox("Disable deep sleep", &m_debug_data.value().disable_deep_sleep)) {
			m_sensor->PushCommand({ .type = backend::SensorCommandType::SET_DEEP_SLEEP_DISABLE,
				.data = (uint32_t)m_debug_data.value().disable_deep_sleep });
			m_sensor->PushCommand({ .type = backend::SensorCommandType::GET_DEEP_SLEEP_DISABLE });
		}
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip)) {
			ImGui::SetTooltip("Use SLEEPMODE_CPU_HALT instead of SLEEPMODE_WAKETIMER");
		}

		ShowLog();
		ImGui::End();
	}

	void Dashboard::ShowLog() {
		
		auto avail_size = ImGui::GetContentRegionAvail().y;
		auto button_size = ImGui::GetTextLineHeightWithSpacing() + (ImGui::GetStyle().FramePadding.x * 2.f);
		auto min_lines_size = ImGui::GetTextLineHeightWithSpacing() * MIN_SHOWN_LOGS;
		if (!ImGui::BeginChild("Log", ImVec2(.0f, std::max(avail_size - button_size, min_lines_size)), ImGuiChildFlags_Borders)) {
			ImGui::EndChild();
			return;
		}

		if (m_log.size() >= MAX_LOG_SIZE) {
			auto erase_end = m_log.rbegin();
			std::advance(erase_end, MAX_LOG_SIZE);
			m_log.erase(m_log.begin(), erase_end.base());
		}

		for (auto const& log_line : m_log) {
			ImGui::Text("%s", log_line.c_str());
		}

		if (m_log_follow_cursor) {
			ImGui::SetScrollY(ImGui::GetScrollMaxY());
		}
		
		ImGui::EndChild();

		if (ImGui::Button("Clear logs")) {
			m_log.clear();
		}
		ImGui::SameLine();
		ImGui::Checkbox("Follow cursor", &m_log_follow_cursor);
	}

	Dashboard::~Dashboard() {
		if (m_ctx) {
			ImGui_ImplOpenGL3_Shutdown();
			ImGui_ImplSDL3_Shutdown();
			ImPlot::DestroyContext();
			ImGui::DestroyContext();

			SDL_GL_DestroyContext(m_ctx);
			m_ctx = nullptr;
		}

		if (m_win) {
			SDL_DestroyWindow(m_win);
			m_win = nullptr;
		}
	}
}