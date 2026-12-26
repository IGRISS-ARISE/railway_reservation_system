#ifndef TYPES_HPP
#define TYPES_HPP

#include <string>
#include <iostream>
#include <iomanip>
#include "Constants.hpp"

namespace Railway {

// ============================================
// SEAT CLASS ENUMERATION
// ============================================
enum class SeatClass { 
    GENERAL, 
    SLEEPER, 
    AC 
};

// ============================================
// BOOKING STATUS ENUMERATION
// ============================================
enum class BookingStatus {
    CONFIRMED,
    RAC,            // Reservation Against Cancellation
    WAITING_LIST,
    CANCELLED
};

// ============================================
// SEAT ALLOCATION STRUCTURE
// ============================================
struct SeatAllocation {
    std::string coach;          // "S7", "A1", "B4"
    int seatNumber;             // 42, 23, etc.
    std::string berthType;      // "Lower", "Upper", "Middle", "Side Lower", "Side Upper", "Window", "Aisle", "RAC"
    
    SeatAllocation() : seatNumber(0) {}
    
    SeatAllocation(std::string c, int num, std::string type) 
        : coach(std::move(c)), seatNumber(num), berthType(std::move(type)) {}
    
    std::string toString() const {
        if (coach.empty() || coach == "WL") return "Not Assigned";
        if (berthType == "RAC") return coach + " (RAC-Shared)";
        return coach + "-" + std::to_string(seatNumber) + " (" + berthType + ")";
    }
    
    bool isAssigned() const {
        return !coach.empty() && coach != "WL";
    }
    
    bool operator==(const SeatAllocation& other) const {
        return coach == other.coach && 
               seatNumber == other.seatNumber && 
               berthType == other.berthType;
    }
};

// ============================================
// FARE BREAKDOWN STRUCTURE
// ============================================
struct FareBreakdown {
    double baseFare;
    double gst;                 // GST percentage
    double reservationCharge;   // Per ticket reservation charge
    double cateringCharge;      // For premium trains (Rajdhani/Shatabdi)
    double total;
    
    FareBreakdown() 
        : baseFare(0), gst(0), reservationCharge(0), cateringCharge(0), total(0) {}
    
    void calculate() {
        total = baseFare + gst + reservationCharge + cateringCharge;
    }
    
    // Validation methods
    bool isValid() const {
        return baseFare >= 0 && gst >= 0 && 
               reservationCharge >= 0 && cateringCharge >= 0 && total >= 0;
    }
    
    void validate() const {
        if (!isValid()) {
            throw std::runtime_error("Invalid fare breakdown: negative values detected");
        }
    }
    
    // Scale fare breakdown proportionally (for partial cancellations)
    void scale(double factor) {
        if (factor < 0 || factor > 1) {
            throw std::runtime_error("Scale factor must be between 0 and 1");
        }
        baseFare *= factor;
        gst *= factor;
        reservationCharge *= factor;
        cateringCharge *= factor;
        calculate();
    }
    
    // Reset to zero
    void reset() {
        baseFare = 0;
        gst = 0;
        reservationCharge = 0;
        cateringCharge = 0;
        total = 0;
    }
    
    void display() const {
        std::cout << "\n╔════════════════════════════════════════╗\n";
        std::cout << "║           FARE BREAKDOWN               ║\n";
        std::cout << "╚════════════════════════════════════════╝\n";
        std::cout << "  Base Fare:           ₹" << std::fixed << std::setprecision(2) << baseFare << "\n";
        std::cout << "  GST (5%):            ₹" << gst << "\n";
        std::cout << "  Reservation Charge:  ₹" << reservationCharge << "\n";
        if (cateringCharge > 0) {
            std::cout << "  Catering Charge:     ₹" << cateringCharge << "\n";
        }
        std::cout << "  " << std::string(40, '-') << "\n";
        std::cout << "  TOTAL:               ₹" << total << "\n";
        std::cout << "+----------------------------------------+\n";
    }
};

// ============================================
// SEAT INFO STRUCTURE (Enhanced)
// ============================================
struct SeatInfo {
    int totalConfirmed;
    int totalRAC;
    int totalWL;
    int availableConfirmed;
    int availableRAC;
    int availableWL;
    
    SeatInfo() 
        : totalConfirmed(0), totalRAC(0), totalWL(0),
          availableConfirmed(0), availableRAC(0), availableWL(0) {}
    
    SeatInfo(int confirmed, int rac, int wl) 
        : totalConfirmed(confirmed), totalRAC(rac), totalWL(wl),
          availableConfirmed(confirmed), availableRAC(rac), availableWL(wl) {}
    
    // Legacy constructor for backward compatibility (single parameter)
    explicit SeatInfo(int total) 
        : totalConfirmed(total), totalRAC(0), totalWL(0),
          availableConfirmed(total), availableRAC(0), availableWL(0) {}
    
    // Check if any seats are available (confirmed, RAC, or WL)
    bool hasAvailability() const {
        return availableConfirmed > 0 || availableRAC > 0 || availableWL > 0;
    }
    
    // Get total booked seats
    int getBookedCount() const {
        return (totalConfirmed - availableConfirmed) + 
               (totalRAC - availableRAC) + 
               (totalWL - availableWL);
    }
};

// ============================================
// UTILITY CONVERSION FUNCTIONS
// ============================================

inline std::string seatClassToString(SeatClass sc) {
    switch(sc) {
        case SeatClass::GENERAL: return "General";
        case SeatClass::SLEEPER: return "Sleeper";
        case SeatClass::AC: return "AC";
        default: return "Unknown";
    }
}

inline SeatClass stringToSeatClass(const std::string& s) {
    if (s == "Sleeper") return SeatClass::SLEEPER;
    if (s == "AC") return SeatClass::AC;
    return SeatClass::GENERAL;
}

inline std::string bookingStatusToString(BookingStatus status) {
    switch(status) {
        case BookingStatus::CONFIRMED: return "CONFIRMED";
        case BookingStatus::RAC: return "RAC";
        case BookingStatus::WAITING_LIST: return "WL";
        case BookingStatus::CANCELLED: return "CANCELLED";
        default: return "UNKNOWN";
    }
}

inline BookingStatus stringToBookingStatus(const std::string& s) {
    if (s == "CONFIRMED") return BookingStatus::CONFIRMED;
    if (s == "RAC") return BookingStatus::RAC;
    if (s == "WL" || s == "WAITING_LIST") return BookingStatus::WAITING_LIST;
    if (s == "CANCELLED") return BookingStatus::CANCELLED;
    return BookingStatus::WAITING_LIST;
}

// Get user-friendly status with emoji
inline std::string bookingStatusToDisplayString(BookingStatus status) {
    switch(status) {
        case BookingStatus::CONFIRMED: return "✅ CONFIRMED";
        case BookingStatus::RAC: return "🔶 RAC";
        case BookingStatus::WAITING_LIST: return "⏳ WAITING LIST";
        case BookingStatus::CANCELLED: return "❌ CANCELLED";
        default: return "❓ UNKNOWN";
    }
}

} // namespace Railway

#endif