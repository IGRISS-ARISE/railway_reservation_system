#ifndef APP_HPP
#define APP_HPP

#include <iostream>
#include <iomanip>
#include <vector>
#include <string>
#include <sstream>
#include <algorithm>
#include <set>
#include "TrainDirectory.hpp"
#include "SeatManager.hpp"
#include "Storage.hpp"
#include "PNRGenerator.hpp"
#include "Booking.hpp"
#include "LinkedList.hpp"
#include "Utils.hpp"
#include "Constants.hpp"

namespace Railway {

class App {
    TrainDirectory directory;
    SeatManager seatManager;
    Storage storage;
    LinkedList<Booking> bookings;
    PNRGenerator pnrGen;
    std::vector<std::string> dates;

public:
    App() : seatManager(&directory) {
        // Generate booking dates
        dates = Utils::nextNDatesYYYYMMDD(Config::BOOKING_DAYS_AHEAD);
        
        // Load trains
        auto trains = storage.loadTrainsOrGenerate(
            Config::GEN_SEATS_DEFAULT, 
            Config::SLEEPER_SEATS_DEFAULT, 
            Config::AC_SEATS_DEFAULT, 
            dates
        );
        directory.setTrains(trains);
        
        // Load bookings
        bookings = storage.loadBookings();
        
        // Preload PNRs
        std::vector<std::string> pnrList;
        for (auto &b : bookings.getAll()) {
            pnrList.push_back(b.getPNR());
        }
        pnrGen.preload(pnrList);
    }

    void run() {
        while (true) {
            Utils::clearScreen();
            displayMainMenu();
            
            int choice = Utils::readInt("Choice: ", 1, 4);
            
            if (choice == 1) handleBook();
            else if (choice == 2) handleCancel();
            else if (choice == 3) handleCheckReservation();
            else break;
            
            Utils::pause();
        }
        
        // Save data before exit
        storage.saveBookings(bookings);
        storage.saveTrains(
            directory.getTrains(), 
            Config::GEN_SEATS_DEFAULT, 
            Config::SLEEPER_SEATS_DEFAULT, 
            Config::AC_SEATS_DEFAULT, 
            dates
        );
        
        displayGoodbye();
    }

private:
    // ============================================
    // MAIN WORKFLOWS
    // ============================================
    
    void handleBook() {
        try {
            // Step 1: Get source and destination
            std::string src = Utils::readNonEmpty("\nEnter Source: ");
            std::string dst = Utils::readNonEmpty("Enter Destination: ");

            // Step 2: Search for trains
            std::vector<const Train*> matches = directory.searchByRoute(src, dst);

            if (matches.empty()) {
                std::cout << "❌ No trains found for this route.\n";
                return;
            }

            // Step 3: Display available trains
            displayTrainTable(matches);

            std::cout << "\n1. Continue to Book Date\n2. Back to Menu\n";
            if (Utils::readInt("Select: ", 1, 2) == 2) return;

            // Step 4: Select travel date
            std::string travelDate = selectTravelDate();
            if (travelDate.empty()) return;

            // Step 5: Select seat class
            SeatClass sc = selectSeatClass();

            // Step 6: Number of tickets
            int tCount = Utils::readInt(
                "Number of Tickets (1-" + std::to_string(Config::MAX_TICKETS_PER_BOOKING) + "): ", 
                1, Config::MAX_TICKETS_PER_BOOKING
            );

            // Step 7: Filter trains that run on selected date
            std::vector<const Train*> available = filterAvailableTrains(matches, travelDate, sc, tCount);

            if (available.empty()) {
                std::cout << "❌ No trains available on " << travelDate << " for " << tCount << " passengers.\n";
                return;
            }

            // Step 8: Display availability
            displayAvailability(available, travelDate, sc, tCount);

            int sel = Utils::readInt("\nSelect Train Index (0 to cancel): ", 0, static_cast<int>(available.size()));
            if (sel == 0) return;

            const Train* selectedTrain = available[sel - 1];

            // Step 9: Check booking status and confirm
            BookingStatus status = selectedTrain->getBookingStatus(travelDate, sc, tCount);
            
            if (!confirmBookingStatus(status)) return;

            // Step 10: Show fare and confirm
            FareBreakdown fb = selectedTrain->calculateFare(sc, tCount);
            fb.display();
            
            std::cout << "\nProceed with booking?\n1. Yes  2. No\n";
            if (Utils::readInt("Choice: ", 1, 2) == 2) return;

            // Step 11: Reserve seats
            Train* mutableTrain = directory.findByNumberMutable(selectedTrain->getTrainNumber());
            if (!mutableTrain) {
                throw NotFoundException::forTrain(selectedTrain->getTrainNumber());
            }
            
            BookingStatus finalStatus = mutableTrain->reserveSeats(travelDate, sc, tCount);
            
            // Step 12: Allocate seats
            auto seatAllocations = mutableTrain->allocateSeats(travelDate, sc, tCount, finalStatus);

            // Step 13: Collect passenger details (WITH VALIDATION)
            std::vector<Passenger> pax = collectPassengerDetails(tCount, seatAllocations);

            // Step 14: Create booking
            Booking b(
                pnrGen.generate(selectedTrain->getTrainNumber()), 
                selectedTrain->getTrainNumber(), 
                travelDate, 
                sc, 
                pax, 
                fb, 
                finalStatus
            );
            bookings.add(b);
            
            // Step 15: Display confirmation
            std::cout << "\n✅ Booking " << bookingStatusToString(finalStatus) << "!\n";
            displayBookingStatusMessage(finalStatus);
            b.display();

        } catch (const std::exception& e) { 
            std::cout << "❌ Error: " << e.what() << "\n"; 
        }
    }

    void handleCancel() {
        try {
            // Step 1: Get PNR
            std::string pnr = Utils::readNonEmpty("\nEnter PNR to cancel: ");
            
            Booking* b = bookings.findIf([&](const Booking& bk) { 
                return bk.getPNR() == pnr && bk.isActive(); 
            });
            
            if (!b) {
                std::cout << "❌ No active booking found with PNR: " << pnr << "\n";
                return;
            }
            
            // Step 2: Display booking details
            b->display();
            
            // Get train info
            const Train* t = directory.findByNumber(b->getTrainNumber());
            if (t) {
                std::cout << "\n📍 Route: " << t->getSource() << " → " << t->getDestination() << "\n";
            }
            
            // Step 3: Show refund policy
            b->displayRefundPolicy();
            
            // Step 4: Select cancellation method
            std::cout << "\n╔════════════════════════════════════════════════════════╗\n";
            std::cout << "║              SELECT CANCELLATION METHOD                ║\n";
            std::cout << "╚════════════════════════════════════════════════════════╝\n";
            std::cout << " 1. Cancel by Passenger Name\n";
            std::cout << " 2. Cancel by Passenger Number\n";
            std::cout << " 3. Cancel All Passengers\n";
            std::cout << " 4. Back to Menu\n";
            
            int method = Utils::readInt("\nSelect method: ", 1, 4);
            if (method == 4) return;
            
            const auto& passengers = b->getPassengers();
            std::vector<std::string> namesToCancel;
            
            // Step 5: Collect passengers to cancel
            if (method == 1) {
                namesToCancel = selectPassengersByName(passengers);
            } else if (method == 2) {
                namesToCancel = selectPassengersByNumber(passengers);
            } else if (method == 3) {
                for (const auto& p : passengers) {
                    namesToCancel.push_back(p.name);
                }
            }
            
            if (namesToCancel.empty()) {
                std::cout << "❌ No passengers selected for cancellation.\n";
                return;
            }
            
            // Step 6: Calculate refund
            double totalBookingRefund = b->calculateRefund();
            double refundPerPassenger = totalBookingRefund / b->getPassengerCount();
            double refundAmount = refundPerPassenger * namesToCancel.size();
            
            // Step 7: Confirm cancellation
            displayCancellationConfirmation(namesToCancel, refundAmount);
            
            std::cout << "\nConfirm cancellation?\n1. Yes  2. No\n";
            if (Utils::readInt("Choice: ", 1, 2) == 2) {
                std::cout << "❌ Cancellation aborted.\n";
                return;
            }
            
            // Step 8: Get seat allocations before canceling
            std::vector<SeatAllocation> seatsToRelease;
            for (const auto& name : namesToCancel) {
                for (const auto& p : passengers) {
                    if (p.name == name) {
                        seatsToRelease.push_back(p.seat);
                        break;
                    }
                }
            }
            
            // Step 9: Perform cancellation (FIXED - uses correct method)
            b->cancelTicketsByNames(namesToCancel);
            
            // Step 10: Release seats back to train (with specific seats)
            if (t) {
                seatManager.releaseSpecificSeats(*t, b->getTravelDate(), b->getSeatClass(), seatsToRelease);
            }
            
            // Step 11: Display success
            displayCancellationSuccess(namesToCancel, refundAmount, b->getPassengerCount() == 0);
            
        } catch (const std::exception& e) { 
            std::cout << "❌ Error: " << e.what() << "\n"; 
        }
    }

    void handleCheckReservation() {
        try {
            std::string pnr = Utils::readNonEmpty("\n🔍 Enter PNR Number: ");
            
            Booking* b = bookings.findIf([&](const Booking& bk) { 
                return bk.getPNR() == pnr; 
            });
            
            if (!b) {
                std::cout << "\n❌ No booking found with PNR: " << pnr << "\n";
                std::cout << "    Please check your PNR and try again.\n";
                return;
            }
            
            // Display booking
            b->display();
            
            // Display train info
            const Train* t = directory.findByNumber(b->getTrainNumber());
            if (t) {
                t->displayDetailed();
            } else {
                std::cout << "\n⚠️  Train details not available in directory.\n";
            }
            
        } catch (const std::exception& e) { 
            std::cout << "❌ Error: " << e.what() << "\n"; 
        }
    }

    // ============================================
    // HELPER METHODS - DISPLAY
    // ============================================
    
    void displayMainMenu() const {
        std::cout << "╔════════════════════════════════════════╗\n";
        std::cout << "║       RAILWAY RESERVATION SYSTEM       ║\n";
        std::cout << "╠════════════════════════════════════════╣\n";
        std::cout << "║ 1. Book Trains                         ║\n";
        std::cout << "║ 2. Cancel Booking                      ║\n";
        std::cout << "║ 3. Check Reservation                   ║\n";
        std::cout << "║ 4. Exit                                ║\n";
        std::cout << "╚════════════════════════════════════════╝\n";
    }
    
    void displayTrainTable(const std::vector<const Train*>& trains) const {
        std::cout << "\n┌───────┬──────────────────────┬──────────────────────┬────────────┬────────────┬──────────────────────┐\n";
        std::cout << "│  No.  │     Train Name       │        Route         │ Departure  │  Duration  │     Runs On Days     │\n";
        std::cout << "├───────┼──────────────────────┼──────────────────────┼────────────┼────────────┼──────────────────────┤\n";
        
        for (const auto* t : trains) {
            std::string trainName = t->getTrainName();
            if (trainName.length() > 20) trainName = trainName.substr(0, 17) + "...";
            
            std::string route = t->getSource() + " → " + t->getDestination();
            if (route.length() > 20) route = route.substr(0, 17) + "...";
            
            std::string schedule = t->getSchedule().serialize();
            if (schedule.length() > 20) schedule = schedule.substr(0, 17) + "...";
            
            std::cout << "│ " << std::left << std::setw(5) << t->getTrainNumber() << " "
                      << "│ " << std::setw(20) << trainName << " "
                      << "│ " << std::setw(20) << route << " "
                      << "│ " << std::setw(10) << t->getDepartureTime() << " "
                      << "│ " << std::setw(10) << t->getDuration() << " "
                      << "│ " << std::setw(20) << schedule << " │\n";
        }
        
        std::cout << "└───────┴──────────────────────┴──────────────────────┴────────────┴────────────┴──────────────────────┘\n";
    }
    
    void displayAvailability(const std::vector<const Train*>& trains, 
                            const std::string& date, SeatClass sc, int count) const {
        std::cout << "\n╔════════════════════════════════════════════════════════════════════════════╗\n";
        std::cout << "║       Availability for " << date << " (" << seatClassToString(sc) << ")";
        std::cout << std::string(40 - seatClassToString(sc).length(), ' ') << "║\n";
        std::cout << "╚════════════════════════════════════════════════════════════════════════════╝\n";
        
        for (size_t i = 0; i < trains.size(); ++i) {
            BookingStatus status = trains[i]->getBookingStatus(date, sc, count);
            int seats = trains[i]->getAvailableSeats(date, sc);
            FareBreakdown fb = trains[i]->calculateFare(sc, count);
            
            std::cout << " [" << (i+1) << "] " << std::left << std::setw(25) << trains[i]->getTrainName() 
                      << " | Seats: " << std::setw(4) << seats 
                      << " | Status: " << std::setw(10) << bookingStatusToString(status)
                      << " | Fare: ₹" << std::fixed << std::setprecision(2) << fb.total << "\n";
        }
    }
    
    void displayCancellationConfirmation(const std::vector<std::string>& names, double refund) const {
        std::cout << "\n╔════════════════════════════════════════════════════════╗\n";
        std::cout << "║              CANCELLATION CONFIRMATION                 ║\n";
        std::cout << "╚════════════════════════════════════════════════════════╝\n";
        std::cout << "  Passengers to be cancelled (" << names.size() << "):\n";
        for (const auto& name : names) {
            std::cout << "    • " << name << "\n";
        }
        std::cout << "  Refund Amount: ₹" << std::fixed << std::setprecision(2) << refund << "\n";
        std::cout << "+--------------------------------------------------------+\n";
    }
    
    void displayCancellationSuccess(const std::vector<std::string>& names, 
                                    double refund, bool allCancelled) const {
        std::cout << "\n✅ Cancellation processed successfully.\n";
        std::cout << "   Tickets Cancelled: " << names.size() << "\n";
        std::cout << "   Passengers: ";
        for (size_t i = 0; i < names.size(); ++i) {
            std::cout << names[i];
            if (i < names.size() - 1) std::cout << ", ";
        }
        std::cout << "\n";
        std::cout << "   Refund Amount: ₹" << std::fixed << std::setprecision(2) << refund << "\n";
        std::cout << "   Refund will be credited to your account within 7-10 working days.\n";
        
        if (allCancelled) {
            std::cout << "\nℹ️  All passengers cancelled. Booking is now inactive.\n";
        }
    }
    
    void displayBookingStatusMessage(BookingStatus status) const {
        if (status == BookingStatus::WAITING_LIST) {
            std::cout << "    Your ticket is on Waiting List. Seats may get confirmed upon cancellations.\n";
        } else if (status == BookingStatus::RAC) {
            std::cout << "    Your ticket is RAC. You have a shared berth.\n";
        }
    }
    
    void displayGoodbye() const {
        Utils::clearScreen();
        std::cout << "\n\n";
        std::cout << "╔════════════════════════════════════════════════════════╗\n";
        std::cout << "║                                                        ║\n";
        std::cout << "║          Thank You for Using Our Service! 🚂           ║\n";
        std::cout << "║                                                        ║\n";
        std::cout << "║        We hope you have a pleasant journey!            ║\n";
        std::cout << "║              Visit us again soon! 😊                   ║\n";
        std::cout << "║                                                        ║\n";
        std::cout << "║          Safe Travels & Happy Journey! 🎫              ║\n";
        std::cout << "║                                                        ║\n";
        std::cout << "╚════════════════════════════════════════════════════════╝\n";
        std::cout << "\n\n";
    }

    // ============================================
    // HELPER METHODS - INPUT
    // ============================================
    
    std::string selectTravelDate() {
        std::cout << "\n╔════════════════════════════════════════════════════════╗\n";
        std::cout << "║           Available Booking Dates (Next 30 Days)       ║\n";
        std::cout << "╚════════════════════════════════════════════════════════╝\n";
        
        std::string today = Utils::getCurrentDateYYYYMMDD();
        std::vector<std::string> futureDates;
        
        for (size_t i = 0; i < dates.size() && futureDates.size() < Config::DISPLAY_DAYS_AHEAD; ++i) {
            if (dates[i] > today) {
                futureDates.push_back(dates[i]);
            }
        }
        
        if (futureDates.empty()) {
            std::cout << "❌ No future dates available for booking.\n";
            return "";
        }
        
        for (size_t i = 0; i < futureDates.size(); ++i) {
            int weekdayIdx = Utils::weekdayIndexFromDate(futureDates[i]);
            std::string dayName = Utils::weekdayName(weekdayIdx);
            std::cout << " [" << std::setw(2) << (i+1) << "] " << futureDates[i] 
                      << " (" << dayName << ")\n";
        }
        
        std::cout << "\nSelect date (1-" << futureDates.size() << ") or 0 to cancel: ";
        int dateChoice = Utils::readInt("", 0, static_cast<int>(futureDates.size()));
        
        if (dateChoice == 0) return "";
        return futureDates[dateChoice - 1];
    }
    
    SeatClass selectSeatClass() const {
        std::cout << "\nSelect Class:\n1. General  2. Sleeper  3. AC\n";
        int cIdx = Utils::readInt("Choice: ", 1, 3);
        
        if (cIdx == 1) return SeatClass::GENERAL;
        if (cIdx == 2) return SeatClass::SLEEPER;
        return SeatClass::AC;
    }
    
    std::vector<Passenger> collectPassengerDetails(int count, 
                                                   const std::vector<SeatAllocation>& seats) {
        std::vector<Passenger> pax;
        std::cout << "\n╔════════════════════════════════════════════════════════╗\n";
        std::cout << "║              ENTER PASSENGER DETAILS                   ║\n";
        std::cout << "╚════════════════════════════════════════════════════════╝\n";
        
        for (int i = 0; i < count; ++i) {
            std::cout << "\n--- Passenger " << (i+1) << " ---\n";
            std::string name = Utils::readPassengerName("Name: ");
            int age = Utils::readAge("Age: ");
            pax.emplace_back(name, age, seats[i]);
        }
        
        return pax;
    }
    
    std::vector<std::string> selectPassengersByName(const std::vector<Passenger>& passengers) {
        std::vector<std::string> selected;
        
        int toCancel = Utils::readInt(
            "\nHow many passengers to cancel (1-" + std::to_string(passengers.size()) + "): ", 
            1, passengers.size()
        );
        
        for (int i = 0; i < toCancel; ++i) {
            std::cout << "\n--- Passenger #" << (i+1) << " to cancel ---\n";
            std::cout << "Available passengers:\n";
            
            for (const auto& p : passengers) {
                if (std::find(selected.begin(), selected.end(), p.name) == selected.end()) {
                    std::cout << "  • " << p.name << " (Age: " << p.age << ")\n";
                }
            }
            
            while (true) {
                std::string name = Utils::readNonEmpty("Enter passenger name: ");
                
                // Check if exists
                auto it = std::find_if(passengers.begin(), passengers.end(),
                    [&](const Passenger& p) { return p.name == name; });
                
                if (it == passengers.end()) {
                    std::cout << "❌ Passenger '" << name << "' not found. Try again.\n";
                } else if (std::find(selected.begin(), selected.end(), name) != selected.end()) {
                    std::cout << "❌ Already selected. Try again.\n";
                } else {
                    selected.push_back(name);
                    break;
                }
            }
        }
        
        return selected;
    }
    
    std::vector<std::string> selectPassengersByNumber(const std::vector<Passenger>& passengers) {
        std::vector<std::string> selected;
        std::set<int> selectedIndices;
        
        int toCancel = Utils::readInt(
            "\nHow many passengers to cancel (1-" + std::to_string(passengers.size()) + "): ", 
            1, passengers.size()
        );
        
        for (int i = 0; i < toCancel; ++i) {
            std::cout << "\n--- Passenger #" << (i+1) << " to cancel ---\n";
            std::cout << "Available passengers:\n";
            
            for (size_t j = 0; j < passengers.size(); ++j) {
if (selectedIndices.find(j) == selectedIndices.end()) {
std::cout << " [" << (j+1) << "] " << passengers[j].name
<< " (Age: " << passengers[j].age << ")\n";
}
}
        while (true) {
            int idx = Utils::readInt(
                "Select passenger number (1-" + std::to_string(passengers.size()) + "): ", 
                1, passengers.size()
            ) - 1;
            
            if (selectedIndices.find(idx) != selectedIndices.end()) {
                std::cout << "❌ Already selected. Choose another.\n";
            } else {
                selectedIndices.insert(idx);
                selected.push_back(passengers[idx].name);
                break;
            }
        }
    }
    
    return selected;
}

// ============================================
// HELPER METHODS - FILTERING
// ============================================

std::vector<const Train*> filterAvailableTrains(const std::vector<const Train*>& trains,
                                                 const std::string& date,
                                                 SeatClass sc,
                                                 int count) const {
    std::vector<const Train*> available;
    
    for (const auto* t : trains) {
        if (t->getSchedule().runsOn(date)) {
            BookingStatus status = t->getBookingStatus(date, sc, count);
            // Include trains with any availability (CONFIRMED, RAC, or WL)
            if (status != BookingStatus::CANCELLED) {
                available.push_back(t);
            }
        }
    }
    
    return available;
}

bool confirmBookingStatus(BookingStatus status) const {
    if (status == BookingStatus::WAITING_LIST) {
        std::cout << "\n⚠️  Only Waiting List available. Do you want to continue?\n";
        std::cout << "1. Yes, book on Waiting List\n2. No, cancel\n";
        return Utils::readInt("Choice: ", 1, 2) == 1;
    } else if (status == BookingStatus::RAC) {
        std::cout << "\n⚠️  Only RAC (Reservation Against Cancellation) available.\n";
        std::cout << "    You will share berth with another passenger.\n";
        std::cout << "1. Yes, book RAC\n2. No, cancel\n";
        return Utils::readInt("Choice: ", 1, 2) == 1;
    }
    return true;
}
};
} // namespace Railway
#endif