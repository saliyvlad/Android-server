#include <iostream>
#include <string>
#include <thread>
#include <atomic>
#include <mutex>
#include <chrono>
#include <fstream>
#include <filesystem>

// Библиотеки ZMQ


// Библиотека JSON
#include <nlohmann/json.hpp>
using json = nlohmann::json;

// Библиотеки ImGui и SDL (базовые заголовки, конкретные зависят от версии vcpkg)
// В реальном проекте vcpkg подтянет пути автоматически.
// Для примера предполагаем стандартную структуру импортов ImGui с SDL2
#include "imgui.h"
#include "imgui/backends/imgui_impl_sdl2.h"
#include "imgui/backends/imgui_impl_opengl3.h"
#include "C:/Users/saliy_03jey6u/Desktop/2course/Android-server/ZMQ/include/zmq.h"
#include "C:/Users/saliy_03jey6u/Desktop/2course/Android-server/SDL/include/SDL3/SDL.h"
#include "C:/Users/saliy_03jey6u/Desktop/2course/Android-server/SDL/include/SDL3/SDL_stdinc.h"
#include "C:/Users/saliy_03jey6u/Desktop/2course/Android-server/SDL/include/SDL3/SDL_platform_defines.h"
#if defined(IMGUI_IMPL_OPENGL_ES2)
#include <GLES2/gl2.h>
#endif
#include <GL/gl.h> // Для Windows

// --- Общая структура данных ---
struct LocationData {
    float latitude = 0.0f;
    float longitude = 0.0f;
    float altitude = 0.0f;
    std::string timestamp = "Нет данных";
    std::atomic<bool> has_new_data{false}; // Флаг нового пакета
    std::mutex mtx; // Мьютекс для безопасной записи
};

// Глобальный флаг остановки
std::atomic<bool> g_running{true};

// --- Функция сервера (Поток 1) ---
void run_server(LocationData* loc) {
    zmq::context_t context(1);
    zmq::socket_t socket(context, zmq::socket_type::rep);
    
    const std::string address = "tcp://*:5555";
    const std::string log_file = "location_log.json";

    std::cout << "[SERVER] Запуск ZMQ сервера на " << address << "..." << std::endl;

    try {
        socket.bind(address);
        std::cout << "[SERVER] Ожидание подключений..." << std::endl;

        while (g_running) {
            zmq::message_t request;
            
            // recv возвращает false при ошибке или закрытии контекста
            auto result = socket.recv(request, zmq::recv_flags::none);
            
            if (!result) {
                if (!g_running) break;
                continue; 
            }

            std::string msg = std::string(static_cast<char*>(request.data()), request.size());
            std::cout << "[SERVER] Получено: " << msg << std::endl;

            try {
                // Парсинг JSON
                json j = json::parse(msg);
                
                // Извлечение данных (защита от отсутствия полей)
                float lat = j.value("latitude", 0.0f);
                float lon = j.value("longitude", 0.0f);
                float alt = j.value("altitude", 0.0f);
                std::string time_str = j.value("timestamp", "Unknown");

                // Запись в общую структуру (Безопасно через mutex)
                {
                    std::lock_guard<std::mutex> lock(loc->mtx);
                    loc->latitude = lat;
                    loc->longitude = lon;
                    loc->altitude = alt;
                    loc->timestamp = time_str;
                    loc->has_new_data = true;
                }

                // Сохранение в файл .json (дописываем в массив или перезаписываем последний)
                // Для простоты запишем последнюю запись в файл
                std::ofstream out_file(log_file, std::ios::trunc); // trunc - перезаписать файл
                if (out_file.is_open()) {
                    json log_entry;
                    log_entry["last_location"] = j;
                    log_entry["received_at"] = time_str; // Можно добавить системное время
                    out_file << log_entry.dump(4); // 4 - отступы для красоты
                    out_file.close();
                    std::cout << "[SERVER] Данные сохранены в " << log_file << std::endl;
                }

                // Ответ клиенту
                std::string response = "OK: Data received and saved.";
                zmq::message_t reply(response.size());
                memcpy(reply.data(), response.c_str(), response.size());
                socket.send(reply, zmq::send_flags::none);

            } catch (const json::exception& e) {
                std::cerr << "[SERVER] Ошибка парсинга JSON: " << e.what() << std::endl;
                std::string err_msg = "ERROR: Invalid JSON format";
                zmq::message_t reply(err_msg.size());
                memcpy(reply.data(), err_msg.c_str(), err_msg.size());
                socket.send(reply, zmq::send_flags::none);
            } catch (const std::exception& e) {
                std::cerr << "[SERVER] Общая ошибка: " << e.what() << std::endl;
            }
            
            // Небольшая задержка, чтобы не грузить CPU вхолостую, если нет сообщений
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    } catch (const zmq::error_t& e) {
        std::cerr << "[SERVER] ZMQ Error: " << e.what() << std::endl;
    }

    std::cout << "[SERVER] Поток сервера остановлен." << std::endl;
}

// --- Функция GUI (Поток 2) ---
void run_gui(LocationData* loc) {
    // Инициализация SDL
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
        std::cout << "[GUI] Error: Could not initialize SDL" << std::endl;
        return;
    }

    // Настройка окна SDL
    SDL_WindowFlags window_flags = (SDL_WindowFlags)(SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    SDL_Window* window = SDL_CreateWindow("Vladislav's ZMQ Server Monitor", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 800, 600, window_flags);
    
    if (!window) {
        std::cout << "[GUI] Error: Could not create window" << std::endl;
        SDL_Quit();
        return;
    }

    // GL Context
    SDL_GLContext gl_context = SDL_GL_CreateContext(window);
    SDL_GL_MakeCurrent(window, gl_context);
    SDL_GL_SetSwapInterval(1); // VSync

    // Setup ImGui
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    // Setup Platform/Renderer backends
    ImGui_ImplSDL2_InitForOpenGL(window, gl_context);
    ImGui_ImplOpenGL3_Init("#version 130"); // Для Windows OpenGL 3.0+

    ImVec4 clear_color = ImVec4(0.1f, 0.1f, 0.1f, 1.0f); // Темная тема (как ты любишь)

    std::cout << "[GUI] Интерфейс запущен." << std::endl;

    bool show_demo_window = false;
    
    while (g_running) {
        // Обработка событий SDL
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL2_ProcessEvent(&event);
            if (event.type == SDL_QUIT)
                g_running = false;
            if (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_CLOSE && event.window.windowID == SDL_GetWindowID(window))
                g_running = false;
        }

        // Новый кадр ImGui
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();

        // --- Основное окно с данными ---
        {
            // Чтение данных (Безопасно через mutex)
            float lat = 0, lon = 0, alt = 0;
            std::string ts = "Ожидание...";
            bool has_data = false;

            {
                std::lock_guard<std::mutex> lock(loc->mtx);
                lat = loc->latitude;
                lon = loc->longitude;
                alt = loc->altitude;
                ts = loc->timestamp;
                has_data = loc->has_new_data.load();
                
                // Сбрасываем флаг после чтения, если нужно (опционально)
                // loc->has_new_data = false; 
            }

            ImGui::SetNextWindowPos(ImVec2(50, 50), ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSize(ImVec2(400, 250), ImGuiCond_FirstUseEver);
            
            if (ImGui::Begin("Монитор местоположения", nullptr, ImGuiWindowFlags_NoCollapse)) {
                ImGui::Text("Статус соединения: %s", g_running ? "Активно" : "Остановлено");
                ImGui::Separator();
                
                if (has_data || ts != "Ожидание...") {
                    ImGui::TextColored(ImVec4(0.0f, 1.0f, 0.0f, 1.0f), "Данные получены!");
                    ImGui::Text("Время пакета: %s", ts.c_str());
                    ImGui::Spacing();
                    ImGui::Text("Широта (Lat):  %.6f", lat);
                    ImGui::Text("Долгота (Lon): %.6f", lon);
                    ImGui::Text("Высота (Alt):  %.2f м", alt);
                    
                    // Визуализация (простая текстовая)
                    ImGui::PlotLines("Координаты", [](void*, int i){ return (i==0)?lat:lon; }, 2, 0, nullptr, -1.0f, 1.0f, ImVec2(0, 50));
                } else {
                    ImGui::TextColored(ImVec4(1.0f, 1.0f, 0.0f, 1.0f), "Ожидание данных от Android...");
                }

                ImGui::Separator();
                if (ImGui::Button("Стоп сервер")) {
                    g_running = false;
                }
            }
            ImGui::End();
        }

        // Рендеринг
        ImGui::Render();
        int display_w, display_h;
        SDL_GL_GetDrawableSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        glClearColor(clear_color.x * clear_color.w, clear_color.y * clear_color.w, clear_color.z * clear_color.w, clear_color.w);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        SDL_GL_SwapWindow(window);
        
        // Небольшой sleep для экономии CPU
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    // Очистка
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();
    SDL_GL_DeleteContext(gl_context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    std::cout << "[GUI] Интерфейс закрыт." << std::endl;
}

int main() {
    std::cout << "=== Запуск C++ ZMQ Server с ImGui ===" << std::endl;
    std::cout << "Автор: Vladislav Saliy" << std::endl;

    // Общая структура данных
    static LocationData locationInfo;

    // Запуск потоков
    std::thread server_thread(run_server, &locationInfo);
    std::thread gui_thread(run_gui, &locationInfo);

    // Ожидание завершения (join)
    // Примечание: GUI поток обычно управляет циклом, при выходе из него ставим g_running=false
    if (gui_thread.joinable()) gui_thread.join();
    if (server_thread.joinable()) server_thread.join();

    std::cout << "Приложение завершено." << std::endl;
    return 0;
}