#ifndef PNRGENERATOR_HPP
#define PNRGENERATOR_HPP

#include <string>
#include <unordered_set>
#include <random>
#include <chrono>
#include <vector>
#include <cstdio>
#include <sstream>
#include <iomanip>
#include "Constants.hpp"
#include "Exceptions.hpp"

namespace Railway {

class PNRGenerator {
    std::unordered_set<std::string> used;
    std::random_device rd;
    std::mt19937 rng;
    
public:
    PNRGenerator() : rng(rd()) {}

    // Preload existing PNRs from storage to prevent duplicates
    void preload(const std::vector<std::string>& existing) {
        for (const auto &p : existing) {
            used.insert(p);
        }
    }

    // Generate unique 10-digit PNR
    std::string generate(int trainNumber) {
        // Format: [3 digits: train suffix][6 digits: timestamp][1 digit: random]
        
        for (int attempt = 0; attempt < Config::PNR_MAX_RETRIES; ++attempt) {
            auto now = std::chrono::system_clock::now().time_since_epoch();
            auto micros = std::chrono::duration_cast<std::chrono::microseconds>(now).count();
            
            // Use last 3 digits of train number
            int prefix = (trainNumber % 1000);
            
            // Use timestamp for middle 6 digits
            long long middle = (micros % 1000000LL);
            
            // Random last digit for extra uniqueness
            std::uniform_int_distribution<int> dist(0, 9);
            int randomDigit = dist(rng);
            
            // Format into exactly 10 digits
            std::ostringstream oss;
            oss << std::setfill('0') << std::setw(3) << prefix
                << std::setw(6) << middle
                << randomDigit;
            
            std::string pnr = oss.str();
            
            // Ensure exactly 10 digits (safety check)
            if (pnr.length() != Config::PNR_LENGTH) {
                continue; // Try again
            }
            
            // Check uniqueness
            if (used.find(pnr) == used.end()) {
                used.insert(pnr);
                return pnr;
            }
        }
        
        // If we couldn't generate after max retries, throw exception
        throw BookingException(
            "Failed to generate unique PNR after " + 
            std::to_string(Config::PNR_MAX_RETRIES) + " attempts"
        );
    }
    
    // Check if PNR exists
    bool exists(const std::string& pnr) const {
        return used.find(pnr) != used.end();
    }
    
    // Get total PNRs generated
    size_t count() const {
        return used.size();
    }
    
    // Clear all PNRs (for testing)
    void clear() {
        used.clear();
    }
};

} // namespace Railway

#endif