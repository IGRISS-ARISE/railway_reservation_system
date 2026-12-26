#ifndef SEATMANAGER_HPP
#define SEATMANAGER_HPP

#include <string>
#include <vector>
#include "TrainDirectory.hpp"
#include "Exceptions.hpp"
#include "Train.hpp"
#include "Types.hpp"

namespace Railway {

/**
 * @brief SeatManager acts as the transaction layer for seat inventory.
 * It ensures that seat reservation and release are handled through 
 * valid business rules and triggers waitlist promotions.
 */
class SeatManager {
    TrainDirectory *directory;
    
public:
    explicit SeatManager(TrainDirectory *dir) : directory(dir) {}

    // ============================================
    // SEAT RESERVATION
    // ============================================
    
    /**
     * Reserve seats and return booking status (CONFIRMED/RAC/WL)
     * @throws BookingException if reservation fails
     */
    BookingStatus reserveOrThrow(const Train &train, const std::string &date, 
                                  SeatClass sc, int count) {
        if (count <= 0) {
            throw BookingException("Seat count must be positive");
        }
        
        // Check if the train runs on that day
        if (!train.getSchedule().runsOn(date)) {
            throw BookingException(
                "Train does not operate on " + date,
                std::to_string(train.getTrainNumber())
            );
        }

        // Fetch the mutable instance from the directory
        Train* mutableTrain = directory->findByNumberMutable(train.getTrainNumber());
        
        if (!mutableTrain) {
            throw NotFoundException::forTrain(train.getTrainNumber());
        }

        // Reserve seats and get status
        BookingStatus status = mutableTrain->reserveSeats(date, sc, count);
        
        return status;
    }

    // ============================================
    // SEAT RELEASE (Legacy - by count)
    // ============================================
    
    /**
     * Release seats by count (triggers waitlist promotion)
     */
    void release(const Train &train, const std::string &date, 
                 SeatClass sc, int count) {
        if (count <= 0) return;
        
        Train* mutableTrain = directory->findByNumberMutable(train.getTrainNumber());
        if (mutableTrain) {
            mutableTrain->releaseSeats(date, sc, count);
            // releaseSeats() internally calls promoteWaitlist()
        }
    }
    
    // ============================================
    // SEAT RELEASE (NEW - specific seats)
    // ============================================
    
    /**
     * Release specific seats (more accurate, triggers waitlist promotion)
     */
    void releaseSpecificSeats(const Train &train, const std::string &date, 
                              SeatClass sc, const std::vector<SeatAllocation>& seats) {
        if (seats.empty()) return;
        
        Train* mutableTrain = directory->findByNumberMutable(train.getTrainNumber());
        if (mutableTrain) {
            mutableTrain->releaseSpecificSeats(date, sc, seats);
            // releaseSpecificSeats() internally calls promoteWaitlist()
        }
    }
    
    // ============================================
    // MANUAL WAITLIST PROMOTION
    // ============================================
    
    /**
     * Manually trigger waitlist promotion for a specific train/date/class
     * (Usually called automatically after cancellations)
     */
    void promoteWaitlist(int trainNumber, const std::string &date, SeatClass sc) {
        Train* mutableTrain = directory->findByNumberMutable(trainNumber);
        if (mutableTrain) {
            mutableTrain->promoteWaitlist(date, sc);
        }
    }
    
    // ============================================
    // QUERY METHODS
    // ============================================
    
    /**
     * Check availability for a booking
     */
    BookingStatus checkAvailability(const Train &train, const std::string &date,
                                     SeatClass sc, int count) const {
        return train.getBookingStatus(date, sc, count);
    }
    
    /**
     * Get available seat count (confirmed only)
     */
    int getAvailableSeats(const Train &train, const std::string &date, 
                          SeatClass sc) const {
        return train.getAvailableSeats(date, sc);
    }
    
    /**
     * Get complete seat information (confirmed + RAC + WL)
     */
    SeatInfo getSeatInfo(const Train &train, const std::string &date,
                         SeatClass sc) const {
        return train.getSeatInfo(date, sc);
    }
};

} // namespace Railway

#endif