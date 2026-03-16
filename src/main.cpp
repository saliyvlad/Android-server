#include <iostream>
#include <string>
#include <thread>
#include <atomic>
#include <mutex>
#include <chrono>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <ctime>
#include <cstring> 

// ZeroMQ
#include <zmq.hpp>

// JSON
#include <json.hpp>
using json = nlohmann::json;

// ImGui & SDL3
#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_opengl3.h"

// Connect SDL3. Path must be configured in CMakeLists.txt
#include <SDL3/SDL.h> 
#include <SDL3/SDL_video.h> 
#include <GL/gl.h>

const std::string LOG_FILE = "C:/Users/saliy_03jey6u/Desktop/2course/Android-server/server_received_data.txt";
const std::string BIND_ADDR = "tcp://0.0.0.0:5555";

struct LocationData {
    float latitude = 0.0f;
    float longitude = 0.0f;
    float altitude = 0.0f;
    std::string timestamp = "No data";
    std::atomic<bool> has_new_data{false};
    std::mutex mtx;
};

std::atomic<bool> g_running{true};

std::string get_timestamp() {
    auto now = std::chrono::system_clock::now();
    auto time_t_now = std::chrono::system_clock::to_time_t(now);
    std::stringstream ss;
    ss << std::put_time(std::localtime(&time_t_now), "%Y-%m-%d %H:%M:%S");
    return ss.str();
}

void save_to_file(int count, const std::string& data) {
    std::ofstream f(LOG_FILE, std::ios::app);
    if (f.is_open()) {
        f << "[" << get_timestamp() << "] Packet #" << count << ": " << data << "\n";
        f.close();
    }
}

void print_all_data() {
    std::cout << "CONTENTS OF " << LOG_FILE << ":" << std::endl;
    std::ifstream f(LOG_FILE);
    if (f.is_open()) {
        std::string content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        if (!content.empty()) std::cout << content << std::endl;
        else std::cout << "[File is empty]" << std::endl;
    } else {
        std::cout << "[File does not exist]" << std::endl;
    }
}


void run_server(LocationData* loc) {
    try {
        zmq::context_t context(1);
        
        
        zmq::socket_t socket(context, ZMQ_REP); 
        
        socket.bind(BIND_ADDR);
        
        std::cout << "Server started on port 5555." << std::endl;
        int packet_count = 0;

        while (g_running) {
            zmq::message_t request;
            
            auto res = socket.recv(request, zmq::recv_flags::none);
            
            if (!res || !g_running) break;

            std::string msg = std::string(static_cast<char*>(request.data()), request.size());
            packet_count++;
            std::cout << "[SERVER] Received packet #" << packet_count << ": " << msg << std::endl;
            
            save_to_file(packet_count, msg);

            if (msg == "PRINT_LOG") {
                print_all_data();
            }

            try {
                json j = json::parse(msg);
                if (j.contains("latitude") && j.contains("longitude")) {
                    float lat = j.value("latitude", 0.0f);
                    float lon = j.value("longitude", 0.0f);
                    float alt = j.value("altitude", 0.0f);
                    std::string ts = j.value("timestamp", get_timestamp());

                    {
                        std::lock_guard<std::mutex> lock(loc->mtx);
                        loc->latitude = lat;
                        loc->longitude = lon;
                        loc->altitude = alt;
                        loc->timestamp = ts;
                        loc->has_new_data = true;
                    }
                }
            } catch (...) {
                
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(500));

            std::string response_text = "Server received packet #" + std::to_string(packet_count) + ". Data from server: Hello from VPS!";
            zmq::message_t reply(response_text.size());
            memcpy(reply.data(), response_text.c_str(), response_text.size());
            socket.send(reply, zmq::send_flags::none);
        }
    } catch (const std::exception& e) {
        std::cerr << "Server error: " << e.what() << std::endl;
    }
    std::cout << "Server stopped" << std::endl;
}


void run_gui(LocationData* loc) {
    
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::cerr << "SDL3 Init Error: " << SDL_GetError() << std::endl;
        return;
    }

    
    SDL_Window* window = SDL_CreateWindow("Vladislav's ZMQ Server (SDL3)", 
                                          800, 600, 
                                          SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_OPENGL);
    
    if (!window) {
        std::cerr << "Window creation error: " << SDL_GetError() << std::endl;
        SDL_Quit();
        return;
    }

    
    SDL_GLContext gl_context = SDL_GL_CreateContext(window);
    if (!gl_context) {
        std::cerr << "OpenGL context creation error: " << SDL_GetError() << std::endl;
        SDL_DestroyWindow(window);
        SDL_Quit();
        return;
    }

    SDL_GL_MakeCurrent(window, gl_context);
    SDL_GL_SetSwapInterval(1); 

    
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    
    ImGui_ImplSDL3_InitForOpenGL(window, gl_context);
    ImGui_ImplOpenGL3_Init("#version 130");

    ImVec4 clear_color = ImVec4(0.1f, 0.1f, 0.1f, 1.0f);

    while (g_running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL3_ProcessEvent(&event);
            if (event.type == SDL_EVENT_QUIT) g_running = false;
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();

        float lat, lon, alt;
        std::string ts;
        bool new_data = false;
        {
            std::lock_guard<std::mutex> lock(loc->mtx);
            lat = loc->latitude;
            lon = loc->longitude;
            alt = loc->altitude;
            ts = loc->timestamp;
            if (loc->has_new_data) {
                new_data = true;
                loc->has_new_data = false;
            }
        }

        ImGui::Begin("Location Monitor");
        ImGui::Text("Status: %s", g_running ? "Active (SDL3)" : "Stopping");
        ImGui::Separator();

        if (ts != "No data") {
            if (new_data) ImGui::TextColored(ImVec4(0, 1, 0, 1), "New data received!");
            ImGui::Text("Time: %s", ts.c_str());
            ImGui::Text("Latitude: %.6f", lat);
            ImGui::Text("Longitude: %.6f", lon);
            ImGui::Text("Altitude: %.2f m", alt);
        } else {
            ImGui::Text("Waiting for data from Android...");
        }

        if (ImGui::Button("Stop")) g_running = false;
        ImGui::End();

        ImGui::Render();
        
        int display_w, display_h;
        
        SDL_GetWindowSizeInPixels(window, &display_w, &display_h);
        
        glViewport(0, 0, display_w, display_h); 
        glClearColor(clear_color.x, clear_color.y, clear_color.z, clear_color.w);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        SDL_GL_SwapWindow(window);
        
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    
    SDL_GL_DestroyContext(gl_context);
    SDL_DestroyWindow(window);
    SDL_Quit();
}

int main() {
    std::cout << "=== Starting C++ Server (SDL3 Version) ===" << std::endl;
    
    static LocationData locationInfo;

    std::thread t_server(run_server, &locationInfo);
    std::thread t_gui(run_gui, &locationInfo);

    t_gui.join(); 
    g_running = false;
    t_server.join();

    std::cout << "Application terminated." << std::endl;
    return 0;
}