#include "dashboard_window.hpp"

#include <glad/gl.h>
#include <SDL3/SDL.h>

#include <imgui.h>
#include <backends/imgui_impl_sdl3.h>
#include <backends/imgui_impl_opengl3.h>
#include <misc/cpp/imgui_stdlib.h>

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

		SDL_Window* win = SDL_CreateWindow(_window_name.c_str(), 800, 800, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);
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
		m_hum{_other.m_hum}
	{
		_other.m_win = nullptr;
		_other.m_sensor = nullptr;
		_other.m_ctx = nullptr;
	}

	Dashboard::Dashboard() :
		m_sensor{},
		m_win{nullptr},
		m_ctx{nullptr},
		m_temp{},
		m_hum{}
	{ }

	Dashboard& Dashboard::operator=(Dashboard&& _other) noexcept {
		m_sensor = std::move(_other.m_sensor);
		m_win = _other.m_win;
		m_ctx = _other.m_ctx;
		m_temp = _other.m_temp;
		m_hum = _other.m_hum;
		_other.m_win = nullptr;
		_other.m_ctx = nullptr;
		return *this;
	}

	void Dashboard::DashboardLoop() {
		bool quit = false;

		while (!quit) {
			if (!m_sensor->IsConnected()) {
				break;
			}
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

			glClearColor(.0f, .0f, .0f, 1.f);
			glClear(GL_COLOR_BUFFER_BIT);

			ImGui_ImplOpenGL3_NewFrame();
			ImGui_ImplSDL3_NewFrame();
			ImGui::NewFrame();

			if (ImGui::Begin("Dashboard")) {
				ShowSensorInfo();
				ImGui::End();
			}

			ImGui::Render();
			ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

			SDL_GL_SwapWindow(m_win);
		}
	}

	void Dashboard::ShowSensorInfo() {
		auto const& sensor_name = m_sensor->GetName();
		ImGui::Text("Sensor name: %s", sensor_name.c_str());
	}

	void Dashboard::ShowData() {

	}

	Dashboard::~Dashboard() {
		if (m_ctx) {
			ImGui_ImplOpenGL3_Shutdown();
			ImGui_ImplSDL3_Shutdown();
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