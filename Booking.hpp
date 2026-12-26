#ifndef BOOKING_HPP
#define BOOKING_HPP

#include <string>
#include <vector>
#include <sstream>
#include <iomanip>
#include <iostream>
#include <algorithm>
#include <cmath>
#include "Passenger.hpp"
#include "Types.hpp"
#include "Exceptions.hpp"
#include "Utils.hpp"
#include "Constants.hpp"

namespace Railway {

class Booking {
    std::string pnr;
    int trainNumber;
    std::string travelDate;
    SeatClass seatClass;
    std::vector<Passenger> passengers;
    double totalFare;
    bool active;
    BookingStatus status;
    FareBreakdown fareBreakdown;

public:
    Booking() 
        : trainNumber(0), seatClass(SeatClass::GENERAL), totalFare(0.0), 
          active(true), status(BookingStatus::CONFIRMED) {}

    Booking(std::string pnr_, int tNum, std::string date, SeatClass sc,
            std::vector<Passenger> pax, const FareBreakdown& fb, BookingStatus bStatus)
        : pnr(std::move(pnr_)), trainNumber(tNum), travelDate(std::move(date)), 
          seatClass(sc), passengers(std::move(pax)), totalFare(fb.total), 
          active(true), status(bStatus), fareBreakdown(fb) {
        
        // Validate on construction
        if (passengers.empty()) {
            throw BookingException("Booking must have at least one passenger", pnr_);
        }
    }

    // ============================================
    // GETTERS
    // ============================================
    const std::string& getPNR() const { return pnr; }
    int getTrainNumber() const { return trainNumber; }
    const std::string& getTravelDate() const { return travelDate; }
    SeatClass getSeatClass() const { return seatClass; }
    bool isActive() const { return active; }
    int getPassengerCount() const { return static_cast<int>(passengers.size()); }
    double getTotalFare() const { return totalFare; }
    const std::vector<Passenger>& getPassengers() const { return passengers; }
    BookingStatus getStatus() const { return status; }
    const FareBreakdown& getFareBreakdown() const { return fareBreakdown; }
    
    // NEW: Get passenger names as vector
    std::vector<std::string> getPassengerNames() const {
        std::vector<std::string> names;
        for (const auto& p : passengers) {
            names.push_back(p.name);
        }
        return names;
    }

    // ============================================
    // STATUS MANAGEMENT
    // ============================================
    
    // NEW: Update booking status (for waitlist promotion)
    void updateStatus(BookingStatus newStatus) {
        if (!active) {
            throw BookingException("Cannot update status of cancelled booking", pnr);
        }
        status = newStatus;
    }

    // ============================================
    // REFUND CALCULATION
    // ============================================
    
    /**
     * Calculate refund amount based on cancellation policy
     * Uses constants from Config namespace
     */
    double calculateRefund() const {
        std::string currentDate = Utils::getCurrentDateYYYYMMDD();
        
        int daysBeforeDeparture;
        try {
            daysBeforeDeparture = Utils::daysBetweenDates(currentDate, travelDate);
        } catch (const DateException&) {
            return 0.0; // Invalid date, no refund
        }
        
        double refundPercentage = 0.0;
        double cancellationCharge = 0.0;
        
        if (daysBeforeDeparture < 0) {
            // Journey already started or completed
            return 0.0;
        } else if (daysBeforeDeparture >= Config::CANCELLATION_THRESHOLD_48H) {
            // More than 48 hours before departure
            refundPercentage = Config::REFUND_PERCENTAGE_48H_PLUS;
            cancellationCharge = Config::CANCELLATION_FEE;
        } else if (daysBeforeDeparture >= Config::CANCELLATION_THRESHOLD_24H) {
            // 24-48 hours before departure
            refundPercentage = Config::REFUND_PERCENTAGE_24_48H;
            cancellationCharge = 0.0;
        } else {
            // Less than 24 hours before departure
            refundPercentage = Config::REFUND_PERCENTAGE_UNDER_24H;
            cancellationCharge = 0.0;
        }
        
        double refundAmount = (totalFare * refundPercentage) - cancellationCharge;
        return (refundAmount > 0) ? refundAmount : 0.0;
    }

    /**
     * Display refund policy before cancellation
     */
    void displayRefundPolicy() const {
        std::string currentDate = Utils::getCurrentDateYYYYMMDD();
        int daysBeforeDeparture = 0;
        
        try {
            daysBeforeDeparture = Utils::daysBetweenDates(currentDate, travelDate);
        } catch (const DateException&) {
            daysBeforeDeparture = -1;
        }
        
        double refundAmount = calculateRefund();
        
        std::cout << "\n╔════════════════════════════════════════════════════════╗\n";
        std::cout << "║              CANCELLATION REFUND POLICY                ║\n";
        std::cout << "╚════════════════════════════════════════════════════════╝\n";
        std::cout << "  Journey Date: " << travelDate << "\n";
        std::cout << "  Days Before Departure: " << daysBeforeDeparture << " days\n";
        std::cout << "  Total Fare Paid: ₹" << std::fixed << std::setprecision(2) << totalFare << "\n";
        std::cout << "  " << std::string(56, '-') << "\n";
        
        if (daysBeforeDeparture < 0) {
            std::cout << "  ❌ No refund (Journey already completed/started)\n";
        } else if (daysBeforeDeparture >= Config::CANCELLATION_THRESHOLD_48H) {
            std::cout << "  ✅ 100% Refund - ₹" << Config::CANCELLATION_FEE << " Cancellation Charge\n";
            std::cout << "  Refund Amount: ₹" << refundAmount << "\n";
        } else if (daysBeforeDeparture >= Config::CANCELLATION_THRESHOLD_24H) {
            std::cout << "  ⚠️  50% Refund (24-48 hours before)\n";
            std::cout << "  Refund Amount: ₹" << refundAmount << "\n";
        } else {
            std::cout << "  ⚠️  25% Refund (Less than 24 hours)\n";
            std::cout << "  Refund Amount: ₹" << refundAmount << "\n";
        }
        std::cout << "+--------------------------------------------------------+\n";
    }

    // ============================================
    // CANCELLATION METHODS
    // ============================================
    
    /**
     * NEW: Cancel tickets by passenger names (CORRECT METHOD)
     * This replaces the broken cancelTickets(int count) method
     */
    void cancelTicketsByNames(const std::vector<std::string>& namesToCancel) {
        if (!active) {
            throw BookingException("Booking is already inactive", pnr);
        }
        
        if (namesToCancel.empty()) {
            throw BookingException("No passengers specified for cancellation", pnr);
        }
        
        int originalCount = passengers.size();
        
        // Remove each named passenger
        for (const auto& name : namesToCancel) {
            auto it = std::find_if(passengers.begin(), passengers.end(),
                [&](const Passenger& p) { return p.name == name; });
            
            if (it != passengers.end()) {
                passengers.erase(it);
            }
        }
        
        int remainingCount = passengers.size();
        
        // If all passengers cancelled, mark booking as inactive
        if (remainingCount == 0) {
            active = false;
            status = BookingStatus::CANCELLED;
            fareBreakdown.reset();
            totalFare = 0.0;
        } else {
            // Partial cancellation - update fare proportionally
            double proportion = static_cast<double>(remainingCount) / originalCount;
            fareBreakdown.scale(proportion);
            totalFare = fareBreakdown.total;
        }
    }
    
    /**
     * Remove single passenger by name
     * Returns true if passenger was found and removed
     */
    bool removePassenger(const std::string& name) {
        if (!active) {
            throw BookingException("Booking is already inactive", pnr);
        }
        
        auto it = std::find_if(passengers.begin(), passengers.end(),
            [&](const Passenger& p) { return p.name == name; });
        
        if (it != passengers.end()) {
            int originalCount = passengers.size();
            passengers.erase(it);
            int remainingCount = passengers.size();
            
            if (remainingCount == 0) {
                active = false;
                status = BookingStatus::CANCELLED;
                fareBreakdown.reset();
                totalFare = 0.0;
            } else {
                double proportion = static_cast<double>(remainingCount) / originalCount;
                fareBreakdown.scale(proportion);
                totalFare = fareBreakdown.total;
            }
            return true;
        }
        return false;
    }

    // ============================================
    // DISPLAY
    // ============================================
    
    void display() const {
        // Calculate dynamic widths based on content
        size_t maxNameLength = 20;
        for (const auto& p : passengers) {
            if (p.name.length() > maxNameLength) {
                maxNameLength = p.name.length();
            }
        }
        
        // Cap at reasonable width
        if (maxNameLength > 50) maxNameLength = 50;
        
        size_t totalWidth = 61;
        
        // Display header
        std::string border(totalWidth, '-');
        std::cout << "\n+" << border << "+\n";
        
        std::string headerTitle = "BOOKING RECEIPT";
        size_t titlePadding = (totalWidth - headerTitle.length()) / 2;
        std::cout << "|" << std::string(titlePadding, ' ') << headerTitle 
                  << std::string(totalWidth - titlePadding - headerTitle.length(), ' ') << "|\n";
        
        std::cout << "+" << border << "+\n";
        
        // PNR and Status
        std::cout << "  PNR: " << std::left << std::setw(20) << pnr
                  << " Status: " << bookingStatusToDisplayString(status) << "\n";
        
        // Train and Date
        std::cout << "  Train: #" << std::left << std::setw(18) << trainNumber
                  << " Date: " << travelDate << "\n";
        
        // Class and Total Fare
        std::cout << "  Class: " << std::left << std::setw(18)
                  << seatClassToString(seatClass)
                  << " Total Fare: ₹" << std::fixed << std::setprecision(2) << totalFare << "\n";
        
        std::cout << "  " << std::string(totalWidth - 2, '-') << "\n";
        
        // Passengers
        std::cout << "  Passengers:\n";
        for (size_t i = 0; i < passengers.size(); ++i) {
            std::string displayName = passengers[i].name;
            if (displayName.length() > maxNameLength) {
                displayName = displayName.substr(0, maxNameLength - 3) + "...";
            }
            
            std::cout << "    " << (i + 1) << ". "
                      << std::left << std::setw(maxNameLength) << displayName
                      << " (Age: " << passengers[i].age << ")\n";
            
            // Show seat allocation if available
            if (passengers[i].seat.isAssigned()) {
                std::cout << "       Seat: " << passengers[i].seat.toString() << "\n";
            }
        }
        
        std::cout << "+" << border << "+\n";
        
        // Show fare breakdown
        if (fareBreakdown.total > 0) {
            std::cout << "\n  Fare Details:\n";
            std::cout << "    Base Fare:           ₹" << std::fixed << std::setprecision(2) 
                      << fareBreakdown.baseFare << "\n";
            std::cout << "    GST (5%):            ₹" << fareBreakdown.gst << "\n";
            std::cout << "    Reservation Charge:  ₹" << fareBreakdown.reservationCharge << "\n";
            
            if (fareBreakdown.cateringCharge > 0) {
                std::cout << "    Catering Charge:     ₹" << fareBreakdown.cateringCharge << "\n";
            }
            
            std::cout << "    " << std::string(totalWidth - 6, '-') << "\n";
            std::cout << "    TOTAL:               ₹" << fareBreakdown.total << "\n";
            std::cout << "+" << border << "+\n";
        }
    }

    // ============================================
    // SERIALIZATION
    // ============================================
    
    std::string serialize() const {
        std::stringstream ss;
        ss << pnr << "|" << trainNumber << "|" << travelDate << "|"
           << seatClassToString(seatClass) << "|"
           << std::fixed << std::setprecision(2) << totalFare << "|"
           << (active ? "1" : "0") << "|"
           << bookingStatusToString(status) << "|";
        
        // Serialize passengers with seat info
        for (size_t i = 0; i < passengers.size(); i++) {
            ss << passengers[i].name << ":" << passengers[i].age << ":"
               << passengers[i].seat.coach << ":" << passengers[i].seat.seatNumber << ":"
               << passengers[i].seat.berthType;
            if (i < passengers.size() - 1) ss << ",";
        }
        
        // Add fare breakdown
        ss << "|" << fareBreakdown.baseFare << ":" << fareBreakdown.gst << ":"
           << fareBreakdown.reservationCharge << ":" << fareBreakdown.cateringCharge;
        
        return ss.str();
    }

    static Booking deserialize(const std::string &line) {
        std::stringstream ss(line);
        std::vector<std::string> parts;
        std::string token;
        while (std::getline(ss, token, '|')) {
            parts.push_back(token);
        }
        
        if (parts.size() < 7) {
            throw FileException("Invalid booking record: insufficient fields");
        }

        Booking b;
        b.pnr = parts[0];
        b.trainNumber = std::stoi(parts[1]);
        b.travelDate = parts[2];
        b.seatClass = stringToSeatClass(parts[3]);
        b.totalFare = std::stod(parts[4]);
        b.active = (parts[5] == "1");
        
        // Handle status (may not exist in old format)
        if (parts.size() > 6 && !parts[6].empty()) {
            b.status = stringToBookingStatus(parts[6]);
        } else {
            b.status = b.active ? BookingStatus::CONFIRMED : BookingStatus::CANCELLED;
        }

        // Parse passengers with seat info
        if (parts.size() > 7 && !parts[7].empty()) {
            std::stringstream passStream(parts[7]);
            std::string passPair;
            while (std::getline(passStream, passPair, ',')) {
                std::stringstream pss(passPair);
                std::string field;
                std::vector<std::string> fields;
                while (std::getline(pss, field, ':')) {
                    fields.push_back(field);
                }
                
                if (fields.size() >= 2) {
                    std::string name = fields[0];
                    int age = std::stoi(fields[1]);
                    
                    // Check if seat info exists
                    if (fields.size() >= 5) {
                        SeatAllocation seat(fields[2], std::stoi(fields[3]), fields[4]);
                        b.passengers.emplace_back(name, age, seat);
                    } else {
                        b.passengers.emplace_back(name, age);
                    }
                }
            }
        }
        
        // Parse fare breakdown if available
        if (parts.size() > 8 && !parts[8].empty()) {
            std::stringstream fbStream(parts[8]);
            std::string field;
            std::vector<std::string> fbFields;
            while (std::getline(fbStream, field, ':')) {
                fbFields.push_back(field);
            }
            
            if (fbFields.size() >= 4) {
                b.fareBreakdown.baseFare = std::stod(fbFields[0]);
                b.fareBreakdown.gst = std::stod(fbFields[1]);
                b.fareBreakdown.reservationCharge = std::stod(fbFields[2]);
                b.fareBreakdown.cateringCharge = std::stod(fbFields[3]);
                b.fareBreakdown.calculate();
            }
        }
        
        return b;
    }
};

} // namespace Railway

#endif