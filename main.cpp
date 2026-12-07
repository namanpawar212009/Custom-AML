#include <iostream>
#include <string>
#include <vector>
#include <cstring>
#include <curl/curl.h>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

// C-compatible struct for easy cross-language interoperability
extern "C" {
    struct Aircraft {
        char icao24[16];
        char callsign[16];
        double latitude;
        double longitude;
        double altitude_meters;
        double velocity_mps;
        double heading;
        bool is_helicopter; // True if ADS-B category indicates Rotorcraft (Category 8)
    };
}

// Helper callback for libcurl to write HTTP response into a std::string
static size_t WriteCallback(void* contents, size_t size, size_t nmemb, void* userp) {
    ((std::string*)userp)->append((char*)contents, size * nmemb);
    return size * nmemb;
}

// Internal helper to perform HTTP GET request
static std::string fetchOpenSkyData(const std::string& url) {
    CURL* curl;
    CURLcode res;
    std::string readBuffer;

    curl = curl_easy_init();
    if (curl) {
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &readBuffer);
        curl_easy_setopt(curl, CURLOPT_USERAGENT, "LiveAirTrafficLib/1.0");
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);

        res = curl_easy_perform(curl);
        if (res != CURLE_OK) {
            std::cerr << "CURL Error: " << curl_easy_strerror(res) << std::endl;
            readBuffer.clear();
        }
        curl_easy_cleanup(curl);
    }
    return readBuffer;
}

extern "C" {

    // Fetches live aircraft inside a geographic bounding box.
    // Returns the number of aircraft populated into out_list (up to max_count).
    int get_live_air_traffic(double lamin, double lomin, double lamax, double lomax, Aircraft* out_list, int max_count) {
        if (!out_list || max_count <= 0) return -1;

        // OpenSky API endpoint with extended=1 to retrieve aircraft category (helicopter vs plane)
        std::string url = "https://opensky-network.org" + std::to_string(lamin) +
                          "&lomin=" + std::to_string(lomin) +
                          "&lamax=" + std::to_string(lamax) +
                          "&lomax=" + std::to_string(lomax) + "&extended=1";

        std::string response = fetchOpenSkyData(url);
        if (response.empty()) return -1;

        try {
            auto parsed = json::parse(response);
            if (!parsed.contains("states") || parsed["states"].is_null()) {
                return 0; // No aircraft currently in this airspace
            }

            int count = 0;
            for (const auto& state : parsed["states"]) {
                if (count >= max_count) break;

                // Ensure valid latitude (index 6) and longitude (index 5)
                if (state[5].is_null() || state[6].is_null()) continue;

                Aircraft& ac = out_list[count];
                std::memset(&ac, 0, sizeof(Aircraft));

                // ICAO24 transponder address (index 0)
                if (state[0].is_string()) {
                    std::strncpy(ac.icao24, state[0].get<std::string>().c_str(), sizeof(ac.icao24) - 1);
                }

                // Callsign (index 1)
                if (state[1].is_string()) {
                    std::strncpy(ac.callsign, state[1].get<std::string>().c_str(), sizeof(ac.callsign) - 1);
                }

                ac.longitude = state[5].get<double>();
                ac.latitude = state[6].get<double>();
                ac.altitude_meters = state[7].is_null() ? 0.0 : state[7].get<double>();
                ac.velocity_mps = state[9].is_null() ? 0.0 : state[9].get<double>();
                ac.heading = state[10].is_null() ? 0.0 : state[10].get<double>();

                // Category (index 17 when extended=1): 8 = Rotorcraft (Helicopter)
                int category = (state.size() > 17 && !state[17].is_null()) ? state[17].get<int>() : 0;
                ac.is_helicopter = (category == 8);

                count++;
            }
            return count;

        } catch (const std::exception& e) {
            std::cerr << "JSON Parse Error: " << e.what() << std::endl;
            return -2;
        }
    }
}
