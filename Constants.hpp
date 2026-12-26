#ifndef CONSTANTS_HPP
#define CONSTANTS_HPP

#include <string>

namespace Railway {
namespace Config {
    
    // ============================================
    // BOOKING CONFIGURATION
    // ============================================
    constexpr int MAX_TICKETS_PER_BOOKING = 6;
    constexpr int BOOKING_DAYS_AHEAD = 90;
    constexpr int DISPLAY_DAYS_AHEAD = 30;
    
    // ============================================
    // SEAT CONFIGURATION
    // ============================================
    constexpr int SEATS_PER_COACH = 72;
    constexpr int GEN_SEATS_DEFAULT = 100;
    constexpr int SLEEPER_SEATS_DEFAULT = 200;
    constexpr int AC_SEATS_DEFAULT = 50;
    
    // RAC and Waiting List ratios (as percentage of confirmed seats)
    constexpr double RAC_PERCENTAGE = 0.10;   // 10% of confirmed seats
    constexpr double WL_PERCENTAGE = 0.20;    // 20% of confirmed seats
    
    // ============================================
    // FARE RATES (per kilometer)
    // ============================================
    constexpr double GENERAL_RATE_PER_KM = 0.45;
    constexpr double SLEEPER_RATE_PER_KM = 1.20;
    constexpr double AC_RATE_PER_KM = 2.50;
    
    // ============================================
    // ADDITIONAL CHARGES
    // ============================================
    constexpr double GST_RATE = 0.05;              // 5% GST
    constexpr double GENERAL_RESERVATION_CHARGE = 0.0;
    constexpr double SLEEPER_RESERVATION_CHARGE = 15.0;
    constexpr double AC_RESERVATION_CHARGE = 40.0;
    constexpr double CATERING_CHARGE_PER_PASSENGER = 50.0;
    
    // ============================================
    // CANCELLATION POLICY
    // ============================================
    constexpr double CANCELLATION_FEE = 50.0;
    constexpr double REFUND_PERCENTAGE_48H_PLUS = 1.0;    // 100%
    constexpr double REFUND_PERCENTAGE_24_48H = 0.5;      // 50%
    constexpr double REFUND_PERCENTAGE_UNDER_24H = 0.25;  // 25%
    constexpr int CANCELLATION_THRESHOLD_48H = 2;         // days
    constexpr int CANCELLATION_THRESHOLD_24H = 1;         // days
    
    // ============================================
    // FILE PATHS
    // ============================================
    const std::string DATA_DIR = "data";
    const std::string TRAINS_FILE = "data/trains.txt";
    const std::string AVAILABILITY_FILE = "data/availability.txt";
    const std::string BOOKINGS_FILE = "data/bookings.txt";
    const std::string BACKUP_SUFFIX = ".backup";
    
    // ============================================
    // PNR GENERATION
    // ============================================
    constexpr int PNR_LENGTH = 10;
    constexpr int PNR_MAX_RETRIES = 10000;
    
    // ============================================
    // VALIDATION LIMITS
    // ============================================
    constexpr int MIN_PASSENGER_AGE = 0;
    constexpr int MAX_PASSENGER_AGE = 120;
    constexpr int MIN_PASSENGER_NAME_LENGTH = 2;
    constexpr int MAX_PASSENGER_NAME_LENGTH = 50;
    constexpr int MIN_TRAIN_NUMBER = 10000;
    constexpr int MAX_TRAIN_NUMBER = 99999;
    
} // namespace Config
} // namespace Railway

#endif