#ifndef TRAIN_HPP
#define TRAIN_HPP

#include <string>
#include <map>
#include <vector>
#include <set>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <iostream>
#include <random>
#include "Types.hpp"
#include "Utils.hpp"
#include "Schedule.hpp"
#include "Constants.hpp"
#include "Exceptions.hpp"

namespace Railway {

class Train {
    int trainNumber;
    std::string trainName;
    std::string source;
    std::string destination;
    std::string sourceState;
    std::string destState;
    int distanceKM;
    Schedule schedule;
    
    // Journey timing information
    std::string departureTime;
    std::string arrivalTime;
    std::string duration;

    // Seat availability: [DateString][SeatClass] -> SeatInfo
    std::map<std::string, std::map<SeatClass, SeatInfo>> availability;
    
    // Track allocated seat numbers to prevent conflicts
    std::map<std::string, std::map<SeatClass, int>> nextSeatNumber;
    
    // NEW: Track which specific seats are allocated (for proper release)
    std::map<std::string, std::map<SeatClass, std::set<int>>> allocatedSeats;

public:
    Train() : trainNumber(0), distanceKM(0) {}
    
    Train(int num, std::string name, std::string src, std::string dest, 
          std::string srcState, std::string dstState, int dist, const Schedule &sched,
          std::string depTime = "06:00 AM", std::string arrTime = "10:00 PM", std::string dur = "16h 00m")
        : trainNumber(num), trainName(std::move(name)), source(std::move(src)), 
          destination(std::move(dest)), sourceState(std::move(srcState)), 
          destState(std::move(dstState)), distanceKM(dist), schedule(sched),
          departureTime(std::move(depTime)), arrivalTime(std::move(arrTime)), duration(std::move(dur)) {}

    // ============================================
    // GETTERS
    // ============================================
    int getTrainNumber() const { return trainNumber; }
    const std::string& getTrainName() const { return trainName; }
    const std::string& getSource() const { return source; }
    const std::string& getDestination() const { return destination; }
    const std::string& getSourceState() const { return sourceState; }
    const std::string& getDestState() const { return destState; }
    int getDistanceKM() const { return distanceKM; }
    const Schedule& getSchedule() const { return schedule; }
    const std::string& getDepartureTime() const { return departureTime; }
    const std::string& getArrivalTime() const { return arrivalTime; }
    const std::string& getDuration() const { return duration; }

    // ============================================
    // AVAILABILITY INITIALIZATION
    // ============================================
    void initializeAvailability(const std::vector<std::string> &dates, int gen, int slp, int ac) {
        // Calculate RAC and WL seats based on constants
        int racSeatsSlp = static_cast<int>(slp * Config::RAC_PERCENTAGE);
        int wlSeatsSlp = static_cast<int>(slp * Config::WL_PERCENTAGE);
        int racSeatsAC = static_cast<int>(ac * Config::RAC_PERCENTAGE);
        int wlSeatsAC = static_cast<int>(ac * Config::WL_PERCENTAGE);
        
        for (const auto &d : dates) {
            if (schedule.runsOn(d)) {
                // General class: no RAC/WL
                availability[d][SeatClass::GENERAL] = SeatInfo(gen, 0, 0);
                
                // Sleeper class: with RAC/WL
                availability[d][SeatClass::SLEEPER] = SeatInfo(slp, racSeatsSlp, wlSeatsSlp);
                
                // AC class: with RAC/WL
                availability[d][SeatClass::AC] = SeatInfo(ac, racSeatsAC, wlSeatsAC);
                
                // Initialize seat number tracking
                nextSeatNumber[d][SeatClass::GENERAL] = 1;
                nextSeatNumber[d][SeatClass::SLEEPER] = 1;
                nextSeatNumber[d][SeatClass::AC] = 1;
                
                // Initialize allocated seats tracking
                allocatedSeats[d][SeatClass::GENERAL].clear();
                allocatedSeats[d][SeatClass::SLEEPER].clear();
                allocatedSeats[d][SeatClass::AC].clear();
            }
        }
    }

    // ============================================
    // SEAT AVAILABILITY QUERIES
    // ============================================
    
    // Get available confirmed seats
    int getAvailableSeats(const std::string &date, SeatClass sc) const {
        auto itDate = availability.find(date);
        if (itDate == availability.end()) return 0;
        auto itClass = itDate->second.find(sc);
        if (itClass == itDate->second.end()) return 0;
        return itClass->second.availableConfirmed;
    }
    
    // Get complete seat info (confirmed + RAC + WL)
    SeatInfo getSeatInfo(const std::string &date, SeatClass sc) const {
        auto itDate = availability.find(date);
        if (itDate == availability.end()) return SeatInfo();
        auto itClass = itDate->second.find(sc);
        if (itClass == itDate->second.end()) return SeatInfo();
        return itClass->second;
    }
    
    // Get booking status based on availability
    BookingStatus getBookingStatus(const std::string &date, SeatClass sc, int count) const {
        auto itDate = availability.find(date);
        if (itDate == availability.end()) return BookingStatus::WAITING_LIST;
        
        auto itClass = itDate->second.find(sc);
        if (itClass == itDate->second.end()) return BookingStatus::WAITING_LIST;
        
        const SeatInfo& info = itClass->second;
        
        // Check availability tier by tier
        if (info.availableConfirmed >= count) {
            return BookingStatus::CONFIRMED;
        }
        
        // RAC only for Sleeper and AC classes
        if (sc != SeatClass::GENERAL && info.availableRAC >= count) {
            return BookingStatus::RAC;
        }
        
        // Waiting List only for Sleeper and AC classes
        if (sc != SeatClass::GENERAL && info.availableWL >= count) {
            return BookingStatus::WAITING_LIST;
        }
        
        // No availability at all
        return BookingStatus::WAITING_LIST;
    }

    // ============================================
    // SEAT RESERVATION
    // ============================================
    
    // Reserve seats and return booking status
    BookingStatus reserveSeats(const std::string &date, SeatClass sc, int count) {
        BookingStatus status = getBookingStatus(date, sc, count);
        
        if (status == BookingStatus::CONFIRMED) {
            availability[date][sc].availableConfirmed -= count;
        } else if (status == BookingStatus::RAC) {
            availability[date][sc].availableRAC -= count;
        } else if (status == BookingStatus::WAITING_LIST) {
            availability[date][sc].availableWL -= count;
        }
        
        return status;
    }

    // ============================================
    // SEAT ALLOCATION (with collision detection)
    // ============================================
    
    std::vector<SeatAllocation> allocateSeats(const std::string &date, SeatClass sc, 
                                               int count, BookingStatus status) {
        std::vector<SeatAllocation> seats;
        
        // Generate coach prefix based on class
        std::string coachPrefix;
        if (sc == SeatClass::GENERAL) coachPrefix = "GEN";
        else if (sc == SeatClass::SLEEPER) coachPrefix = "S";
        else coachPrefix = "A";
        
        // For waiting list, don't assign actual seats
        if (status == BookingStatus::WAITING_LIST) {
            for (int i = 0; i < count; ++i) {
                seats.emplace_back("WL", 0, "Waiting List");
            }
            return seats;
        }
        
        // For RAC, assign shared berths (no specific seat numbers)
        if (status == BookingStatus::RAC) {
            for (int i = 0; i < count; ++i) {
                int seatNum = getNextAvailableSeat(date, sc);
                int coach = (seatNum - 1) / Config::SEATS_PER_COACH + 1;
                seats.emplace_back(coachPrefix + std::to_string(coach), 0, "RAC");
            }
            return seats;
        }
        
        // For confirmed seats, allocate with berth types
        std::vector<std::string> berthTypes;
        if (sc == SeatClass::GENERAL) {
            berthTypes = {"Window", "Aisle", "Middle"};
        } else {
            berthTypes = {"Lower", "Middle", "Upper", "Side Lower", "Side Upper"};
        }
        
        for (int i = 0; i < count; ++i) {
            int seatNum = getNextAvailableSeat(date, sc);
            int coach = (seatNum - 1) / Config::SEATS_PER_COACH + 1;
            int seatInCoach = ((seatNum - 1) % Config::SEATS_PER_COACH) + 1;
            
            // Assign berth type cyclically
            std::string berthType = berthTypes[seatInCoach % berthTypes.size()];
            
            seats.emplace_back(coachPrefix + std::to_string(coach), seatInCoach, berthType);
            
            // Mark seat as allocated
            allocatedSeats[date][sc].insert(seatNum);
        }
        
        return seats;
    }

    // ============================================
    // SEAT RELEASE (with specific seat tracking)
    // ============================================
    
    // Release seats by count (legacy method)
    void releaseSeats(const std::string &date, SeatClass sc, int count) {
        auto itDate = availability.find(date);
        if (itDate == availability.end()) return;
        
        auto &info = itDate->second[sc];
        info.availableConfirmed = std::min(info.totalConfirmed, 
                                           info.availableConfirmed + count);
        
        // After releasing seats, try to promote waitlist
        promoteWaitlist(date, sc);
    }
    
    // NEW: Release specific seats (more accurate)
    void releaseSpecificSeats(const std::string &date, SeatClass sc, 
                              const std::vector<SeatAllocation>& seats) {
        if (seats.empty()) return;
        
        auto itDate = availability.find(date);
        if (itDate == availability.end()) return;
        
        int confirmedReleased = 0;
        int racReleased = 0;
        
        for (const auto& seat : seats) {
            if (seat.berthType == "RAC") {
                racReleased++;
            } else if (seat.coach != "WL" && !seat.coach.empty()) {
                confirmedReleased++;
                
                // Remove from allocated set (reconstruct seat number from allocation)
                // This is approximate - in real system, track seat->booking mapping
            }
        }
        
        auto &info = itDate->second[sc];
        
        if (confirmedReleased > 0) {
            info.availableConfirmed = std::min(info.totalConfirmed, 
                                               info.availableConfirmed + confirmedReleased);
        }
        
        if (racReleased > 0) {
            info.availableRAC = std::min(info.totalRAC, 
                                         info.availableRAC + racReleased);
        }
        
        // After releasing seats, try to promote waitlist
        promoteWaitlist(date, sc);
    }

    // ============================================
    // WAITLIST PROMOTION (NEW FEATURE)
    // ============================================
    
    void promoteWaitlist(const std::string &date, SeatClass sc) {
        auto itDate = availability.find(date);
        if (itDate == availability.end()) return;
        
        auto &info = itDate->second[sc];
        
        // Promote RAC to CONFIRMED if confirmed seats become available
        if (info.availableConfirmed > 0 && info.availableRAC < info.totalRAC) {
            int racBooked = info.totalRAC - info.availableRAC;
            int toPromote = std::min(info.availableConfirmed, racBooked);
            
            if (toPromote > 0) {
                info.availableConfirmed -= toPromote;
                info.availableRAC += toPromote;
                
                std::cout << "🔔 " << toPromote << " RAC ticket(s) promoted to CONFIRMED on "
                          << trainName << " (" << date << ")\n";
            }
        }
        
        // Promote WL to RAC if RAC slots become available
        if (info.availableRAC > 0 && info.availableWL < info.totalWL) {
            int wlBooked = info.totalWL - info.availableWL;
            int toPromote = std::min(info.availableRAC, wlBooked);
            
            if (toPromote > 0) {
                info.availableRAC -= toPromote;
                info.availableWL += toPromote;
                
                std::cout << "🔔 " << toPromote << " WL ticket(s) promoted to RAC on "
                          << trainName << " (" << date << ")\n";
            }
        }
    }

    // ============================================
    // FARE CALCULATION
    // ============================================
    
    // Calculate per-passenger base fare
    double perPassengerFare(SeatClass sc) const {
        double rate = 0.0;
        switch (sc) {
            case SeatClass::GENERAL: 
                rate = Config::GENERAL_RATE_PER_KM; 
                break;
            case SeatClass::SLEEPER: 
                rate = Config::SLEEPER_RATE_PER_KM; 
                break;
            case SeatClass::AC:      
                rate = Config::AC_RATE_PER_KM; 
                break;
        }
        return distanceKM * rate;
    }
    
    // Calculate detailed fare breakdown for multiple passengers
    FareBreakdown calculateFare(SeatClass sc, int passengerCount) const {
        FareBreakdown fb;
        
        // Base fare
        fb.baseFare = perPassengerFare(sc) * passengerCount;
        
        // GST
        fb.gst = fb.baseFare * Config::GST_RATE;
        
        // Reservation charge (varies by class)
        double resCharge = 0.0;
        switch (sc) {
            case SeatClass::GENERAL: 
                resCharge = Config::GENERAL_RESERVATION_CHARGE; 
                break;
            case SeatClass::SLEEPER: 
                resCharge = Config::SLEEPER_RESERVATION_CHARGE; 
                break;
            case SeatClass::AC:      
                resCharge = Config::AC_RESERVATION_CHARGE; 
                break;
        }
        fb.reservationCharge = resCharge * passengerCount;
        
        // Catering charge (for premium trains like Rajdhani, Shatabdi)
        fb.cateringCharge = 0.0;
        if (trainName.find("Rajdhani") != std::string::npos || 
            trainName.find("Shatabdi") != std::string::npos) {
            fb.cateringCharge = Config::CATERING_CHARGE_PER_PASSENGER * passengerCount;
        }
        
        // Calculate total
        fb.calculate();
        
        // Validate
        fb.validate();
        
        return fb;
    }

    // ============================================
    // DISPLAY
    // ============================================
    
    // Display train row in table format
    void displayRow() const {
        std::cout << "│ " << std::left << std::setw(6) << trainNumber 
                  << "│ " << std::setw(20) << (trainName.size() > 20 ? trainName.substr(0,17)+"..." : trainName)
                  << "│ " << std::setw(18) << (source + "→" + destination)
                  << "│ " << std::setw(10) << departureTime
                  << "│ " << std::setw(10) << duration << " │\n";
    }
    
    // Display detailed train information
    void displayDetailed() const {
        std::cout << "\n╔════════════════════════════════════════════════════════╗\n";
        std::cout << "║                  TRAIN INFORMATION                     ║\n";
        std::cout << "╚════════════════════════════════════════════════════════╝\n";
        std::cout << "  Train Number: " << trainNumber << "\n";
        std::cout << "  Train Name: " << trainName << "\n";
        std::cout << "  Route: " << source << ", " << sourceState 
                  << " → " << destination << ", " << destState << "\n";
        std::cout << "  Distance: " << distanceKM << " km\n";
        std::cout << "  Departure: " << departureTime << " | Arrival: " << arrivalTime << "\n";
        std::cout << "  Duration: " << duration << "\n";
        std::cout << "  Schedule: " << schedule.toDisplayString() << "\n";
        std::cout << "+--------------------------------------------------------+\n";
    }

    // ============================================
    // SERIALIZATION
    // ============================================
    
    std::string serializeBase() const {
        std::stringstream ss;
        ss << trainNumber << "|" << trainName << "|" << source << "|" 
           << destination << "|" << sourceState << "|" << destState << "|" 
           << distanceKM << "|" << schedule.serialize() << "|"
           << departureTime << "|" << arrivalTime << "|" << duration;
        return ss.str();
    }

    static Train deserializeBase(const std::string &line) {
        std::stringstream ss(line);
        std::vector<std::string> parts;
        std::string token;
        while (std::getline(ss, token, '|')) {
            parts.push_back(token);
        }
        
        if (parts.size() < 8) {
            throw FileException("Corrupt train data: insufficient fields");
        }
        
        // Handle both old format (without timing) and new format (with timing)
        if (parts.size() >= 11) {
            // New format with timing information
            return Train(std::stoi(parts[0]), parts[1], parts[2], parts[3], 
                        parts[4], parts[5], std::stoi(parts[6]), 
                        Schedule::deserialize(parts[7]),
                        parts[8], parts[9], parts[10]);
        } else {
            // Old format - use default timing
            return Train(std::stoi(parts[0]), parts[1], parts[2], parts[3], 
                        parts[4], parts[5], std::stoi(parts[6]), 
                        Schedule::deserialize(parts[7]));
        }
    }

private:
    // ============================================
    // HELPER METHODS
    // ============================================
    
    // Get next available seat number with collision detection
    int getNextAvailableSeat(const std::string &date, SeatClass sc) {
        int seatNum = nextSeatNumber[date][sc];
        
        // Check for collisions and skip already allocated seats
        while (allocatedSeats[date][sc].count(seatNum) > 0) {
            seatNum++;
        }
        
        // Update next seat number
        nextSeatNumber[date][sc] = seatNum + 1;
        
        return seatNum;
    }
};

} // namespace Railway

#endif