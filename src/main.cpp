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
#include <vector>

#include <zmq.hpp>
#include <json.hpp>
using json = nlohmann::json;

#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_opengl3.h"
#include "implot.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_video.h>
#include <GL/gl.h>

const std::string LOG_FILE = "C:/Users/saliy_03jey6u/Desktop/2course/Android-server/server_received_data.json";
const std::string BIND_ADDR = "tcp://0.0.0.0:5555";

struct TelemetryData {
    double latitude = 0.0;
    double longitude = 0.0;
    double altitude = 0.0;
    float accuracy = 0.0f;
    long long timestamp = 0;
    std::string current_time = "No time";

    std::string cellType = "UNKNOWN";
    int signalDbm = 0;
    int asuLevel = 0;
    int timingAdvance = -1;
    
    std::string mcc = "";
    std::string mnc = "";
    std::string cid = "";
    std::string tac = "";
    std::string pci = "";
    std::string band = "";
    int arfcn = 0;

    int rsrp = 0;
    int rsrq = 0;
    int rssi = 0;
    int rssnr = 0;
    int cqi = 0;
    int sinr = 0;
    std::string bsic = "";

    std::atomic<bool> has_new_data{false};
    std::mutex mtx;
};

struct PlotData {
    std::vector<double> time;
    std::vector<double> rsrp_history;
    std::vector<double> rssi_history;
    std::vector<double> rsrq_history;
    std::vector<double> asu_history;
    
    std::mutex mtx;
    double current_time_offset = 0.0;
};

PlotData g_plot_data;
std::atomic<bool> g_running{true};
const int MAX_HISTORY_POINTS = 100;

std::string get_system_timestamp() {
    auto now = std::chrono::system_clock::now();
    auto time_t_now = std::chrono::system_clock::to_time_t(now);
    std::stringstream ss;
    ss << std::put_time(std::localtime(&time_t_now), "%Y-%m-%d %H:%M:%S");
    return ss.str();
}

void save_to_file(int count, const std::string& data) {
    std::ofstream f(LOG_FILE, std::ios::app);
    if (f.is_open()) {
        f << "[" << get_system_timestamp() << "] Packet #" << count << ": " << data << "\n";
        f.close();
    }
}

void update_plot_data(const TelemetryData& data) {
    std::lock_guard<std::mutex> lock(g_plot_data.mtx);
    
    g_plot_data.current_time_offset += 1.0;
    
    g_plot_data.time.push_back(g_plot_data.current_time_offset);
    g_plot_data.rsrp_history.push_back(static_cast<double>(data.rsrp));
    g_plot_data.rssi_history.push_back(static_cast<double>(data.rssi));
    
    if (data.cellType == "NR") {
        g_plot_data.rsrq_history.push_back(static_cast<double>(data.sinr));
    } else {
        g_plot_data.rsrq_history.push_back(static_cast<double>(data.rsrq));
    }
    
    g_plot_data.asu_history.push_back(static_cast<double>(data.asuLevel));

    if (g_plot_data.time.size() > MAX_HISTORY_POINTS) {
        g_plot_data.time.erase(g_plot_data.time.begin());
        g_plot_data.rsrp_history.erase(g_plot_data.rsrp_history.begin());
        g_plot_data.rssi_history.erase(g_plot_data.rssi_history.begin());
        g_plot_data.rsrq_history.erase(g_plot_data.rsrq_history.begin());
        g_plot_data.asu_history.erase(g_plot_data.asu_history.begin());
    }
}

void run_server(TelemetryData* data) {
    try {
        zmq::context_t context(1);
        zmq::socket_t socket(context, ZMQ_REP);
        socket.bind(BIND_ADDR);

        std::cout << "=== Server Started on port 5555 ===" << std::endl;
        int packet_count = 0;

        while (g_running) {
            zmq::message_t request;
            auto res = socket.recv(request, zmq::recv_flags::none);

            if (!res || !g_running) break;

            std::string msg = std::string(static_cast<char*>(request.data()), request.size());
            packet_count++;
            
            try {
                json j = json::parse(msg);

                double lat = j.value("latitude", 0.0);
                double lon = j.value("longitude", 0.0);
                double alt = j.value("altitude", 0.0);
                float acc = j.value("accuracy", 0.0f);
                long long ts = j.value("timestamp", 0LL);
                std::string c_time = j.value("current_time", get_system_timestamp());

                std::string type = j.value("cell_type", "UNKNOWN");
                int sig = j.value("signal_dbm", 0);
                int asu = j.value("asu_level", 0);
                int ta = j.value("timing_advance", -1);
                
                std::string mcc_val = j.value("mcc", "");
                std::string mnc_val = j.value("mnc", "");
                std::string cid_val = j.value("cid", "");
                std::string tac_val = j.value("tac", "");
                std::string pci_val = j.value("pci", "");
                std::string band_val = j.value("band", "");
                int arfcn_val = j.value("arfcn", 0);

                int rsrp_val = j.value("rsrp", 0);
                int rsrq_val = j.value("rsrq", 0);
                int rssi_val = j.value("rssi", 0);
                int rssnr_val = j.value("rssnr", 0);
                int cqi_val = j.value("cqi", 0);
                int sinr_val = j.value("sinr", 0);
                std::string bsic_val = j.value("bsic", "");

                {
                    std::lock_guard<std::mutex> lock(data->mtx);
                    data->latitude = lat;
                    data->longitude = lon;
                    data->altitude = alt;
                    data->accuracy = acc;
                    data->timestamp = ts;
                    data->current_time = c_time;

                    data->cellType = type;
                    data->signalDbm = sig;
                    data->asuLevel = asu;
                    data->timingAdvance = ta;
                    
                    data->mcc = mcc_val;
                    data->mnc = mnc_val;
                    data->cid = cid_val;
                    data->tac = tac_val;
                    data->pci = pci_val;
                    data->band = band_val;
                    data->arfcn = arfcn_val;

                    data->rsrp = rsrp_val;
                    data->rsrq = rsrq_val;
                    data->rssi = rssi_val;
                    data->rssnr = rssnr_val;
                    data->cqi = cqi_val;
                    data->sinr = sinr_val;
                    data->bsic = bsic_val;
                    
                    data->has_new_data = true;
                }

                update_plot_data(*data);

                std::cout << "[#" << packet_count << "] " 
                          << type << " | Sig: " << sig << " dBm (ASU:" << asu << ") "
                          << "| MCC/MNC: " << mcc_val << "/" << mnc_val 
                          << "| CID: " << cid_val 
                          << "| Lat: " << lat << ", Lon: " << lon;
                
                if (type == "LTE") std::cout << " | CQI: " << cqi_val << " | RSSNR: " << rssnr_val;
                if (type == "NR")  std::cout << " | SINR: " << sinr_val;
                
                std::cout << std::endl;

                save_to_file(packet_count, msg);

            } catch (const std::exception& e) {
                std::cerr << "JSON Parse Error: " << e.what() << std::endl;
            }

            const std::string response_text = "OK";
            zmq::message_t reply(response_text.size());
            memcpy(reply.data(), response_text.c_str(), response_text.size());
            socket.send(reply, zmq::send_flags::none);

            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    } catch (const std::exception& e) {
        std::cerr << "Server Critical Error: " << e.what() << std::endl;
    }
    std::cout << "Server Stopped." << std::endl;
}

void run_gui(TelemetryData* data) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::cerr << "SDL Init Error: " << SDL_GetError() << std::endl;
        return;
    }

    SDL_Window* window = SDL_CreateWindow("Telemetry Server (With ImPlot Graphs)", 
                                          1200, 900, 
                                          SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_OPENGL);
    if (!window) {
        std::cerr << "Window Error: " << SDL_GetError() << std::endl;
        SDL_Quit();
        return;
    }

    SDL_GLContext gl_context = SDL_GL_CreateContext(window);
    SDL_GL_MakeCurrent(window, gl_context);
    SDL_GL_SetSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImPlot::CreateContext();
    
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    ImGui_ImplSDL3_InitForOpenGL(window, gl_context);
    ImGui_ImplOpenGL3_Init("#version 130");

    ImVec4 clear_color = ImVec4(0.15f, 0.15f, 0.15f, 1.0f);

    while (g_running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL3_ProcessEvent(&event);
            if (event.type == SDL_EVENT_QUIT) g_running = false;
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();

        double lat, lon, alt;
        float acc;
        std::string c_time;
        std::string type, mcc, mnc, cid, tac, pci, band, bsic;
        int sig, asu, ta, arfcn;
        int rsrp, rsrq, rssi, rssnr, cqi, sinr;
        
        {
            std::lock_guard<std::mutex> lock(data->mtx);
            lat = data->latitude;
            lon = data->longitude;
            alt = data->altitude;
            acc = data->accuracy;
            c_time = data->current_time;
            
            type = data->cellType;
            sig = data->signalDbm;
            asu = data->asuLevel;
            ta = data->timingAdvance;
            mcc = data->mcc;
            mnc = data->mnc;
            cid = data->cid;
            tac = data->tac;
            pci = data->pci;
            band = data->band;
            arfcn = data->arfcn;
            
            rsrp = data->rsrp;
            rsrq = data->rsrq;
            rssi = data->rssi;
            rssnr = data->rssnr;
            cqi = data->cqi;
            sinr = data->sinr;
            bsic = data->bsic;
        }

        ImGui::Begin("Telemetry Monitor");
        
        ImGui::TextColored(ImVec4(0, 1, 0, 1), "Status: Active");
        ImGui::SameLine();
        ImGui::Text("| Time: %s", c_time.c_str());
        ImGui::Separator();

        ImGui::Text("GPS Location:");
        ImGui::Indent();
        ImGui::Text("Latitude:  %.6f", lat);
        ImGui::Text("Longitude: %.6f", lon);
        ImGui::Text("Altitude:  %.2f m", alt);
        ImGui::Text("Accuracy:  %.2f m", acc);
        ImGui::Unindent();
        
        ImGui::Separator();

        ImGui::Text("Cell Information (%s):", type.c_str());
        ImGui::Indent();
        
        ImVec4 sigColor = ImVec4(1, 1, 1, 1);
        if (sig > -80) sigColor = ImVec4(0, 1, 0, 1);       
        else if (sig > -95) sigColor = ImVec4(1, 1, 0, 1);  
        else if (sig > -110) sigColor = ImVec4(1, 0.5, 0, 1); 
        else sigColor = ImVec4(1, 0, 0, 1);                 

        ImGui::TextColored(sigColor, "Signal Strength: %d dBm (ASU: %d)", sig, asu);
        
        if (!mcc.empty() || !mnc.empty())
            ImGui::Text("Operator: MCC=%s | MNC=%s", mcc.c_str(), mnc.c_str());
        if (!cid.empty()) ImGui::Text("Cell ID: %s", cid.c_str());
        if (!tac.empty()) ImGui::Text("Area Code: %s", tac.c_str());
        if (!pci.empty()) ImGui::Text("Physical ID: %s", pci.c_str());
        if (!band.empty()) ImGui::Text("Band: %s | ARFCN: %d", band.c_str(), arfcn);

        ImGui::Spacing();
        ImGui::TextColored(ImVec4(0.5f, 0.8f, 1.0f, 1.0f), "Signal Metrics:");
        ImGui::Indent();
        if (type == "LTE" || type == "NR") {
            ImGui::Text("RSRP: %d dBm | RSRQ: %d dB | RSSI: %d dBm", rsrp, rsrq, rssi);
        }
        if (type == "LTE") ImGui::Text("RSSNR: %d dB | CQI: %d", rssnr, cqi);
        if (type == "NR") ImGui::Text("SS-SINR: %d dB", sinr);
        if (type == "GSM") {
            ImGui::Text("RSSI: %d dBm", rssi);
            if (!bsic.empty()) ImGui::Text("BSIC: %s", bsic.c_str());
        }
        if (ta >= 0) ImGui::Text("Timing Advance: %d", ta);
        ImGui::Unindent();
        ImGui::Unindent();

        ImGui::Separator();
        if (ImGui::Button("Stop Server", ImVec2(120, 30))) g_running = false;
        ImGui::End();

                ImGui::Begin("Signal Strength Graphs (Real-time)");
        
        if (ImPlot::BeginPlot("Signal History", ImVec2(-1, 300))) {
            ImPlot::SetupAxes("Time (s)", "Power (dBm / dB)");
            ImPlot::SetupAxisLimits(ImAxis_Y1, -120, -40); 
            
            std::lock_guard<std::mutex> lock(g_plot_data.mtx);
            
            if (!g_plot_data.time.empty()) {
                int count = static_cast<int>(g_plot_data.time.size());
                
                ImPlot::PlotLine("RSRP / SS-RSRP", 
                                 g_plot_data.time.data(), 
                                 g_plot_data.rsrp_history.data(), 
                                 count);
                
                ImPlot::PlotLine("RSSI", 
                                 g_plot_data.time.data(), 
                                 g_plot_data.rssi_history.data(), 
                                 count); 

                std::string qualityLabel = (type == "NR") ? "SS-SINR" : "RSRQ";
                ImPlot::PlotLine(qualityLabel.c_str(), 
                                 g_plot_data.time.data(), 
                                 g_plot_data.rsrq_history.data(), 
                                 count);
            }
            
            ImPlot::EndPlot();
        }
        
        
        if (ImPlot::BeginPlot("ASU Level", ImVec2(-1, 150))) {
            ImPlot::SetupAxes("Time (s)", "ASU");
            ImPlot::SetupAxisLimits(ImAxis_Y1, 0, 100);
            
            std::lock_guard<std::mutex> lock(g_plot_data.mtx);
            if (!g_plot_data.time.empty()) {
                int count = static_cast<int>(g_plot_data.time.size());
                
                ImPlot::PlotLine("ASU", 
                                 g_plot_data.time.data(), 
                                 g_plot_data.asu_history.data(), 
                                 count);
            }
            ImPlot::EndPlot();
        }

        ImGui::End();

        ImGui::Render();
        int display_w, display_h;
        SDL_GetWindowSizeInPixels(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        glClearColor(clear_color.x, clear_color.y, clear_color.z, clear_color.w);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        SDL_GL_SwapWindow(window);

        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }

    ImPlot::DestroyContext();
    ImGui::DestroyContext();
    SDL_GL_DestroyContext(gl_context);
    SDL_DestroyWindow(window);
    SDL_Quit();
}

int main() {
    std::cout << "Starting Full Telemetry Server with Graphs..." << std::endl;
    
    static TelemetryData telemetryInfo;

    std::thread t_server(run_server, &telemetryInfo);
    std::thread t_gui(run_gui, &telemetryInfo);

    t_gui.join();
    g_running = false;
    t_server.join();

    std::cout << "Application Terminated." << std::endl;
    return 0;
}