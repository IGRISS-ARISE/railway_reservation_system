#ifndef STORAGE_HPP
#define STORAGE_HPP

#include <string>
#include <fstream>
#include <vector>
#include <sys/stat.h>
#include <map>
#include <ctime>
#include <sstream>
#include <iomanip>

#ifdef _WIN32
#include <direct.h>
#include <io.h>
#define ACCESS _access
#define UNLINK _unlink
#else
#include <unistd.h>
#define ACCESS access
#define UNLINK unlink
#endif

#include "LinkedList.hpp"
#include "Train.hpp"
#include "Booking.hpp"
#include "Utils.hpp"
#include "Constants.hpp"
#include "Exceptions.hpp"

namespace Railway {

class Storage {
    // Maximum number of backup files to keep
    static constexpr int MAX_BACKUPS = 3;

public:
    Storage() { 
        ensureDataDirectory(); 
    }

    // ============================================
    // DIRECTORY MANAGEMENT
    // ============================================
    
    void ensureDataDirectory() {
        #ifdef _WIN32
            _mkdir(Config::DATA_DIR.c_str());
        #else
            mkdir(Config::DATA_DIR.c_str(), 0755);
        #endif
    }

    // ============================================
    // TRAIN LOADING (with availability fix)
    // ============================================
    
    std::vector<Train> loadTrainsOrGenerate(int gen, int slp, int ac, 
                                           const std::vector<std::string>& dates) {
        std::vector<Train> trains;
        std::ifstream tf(Config::TRAINS_FILE);
        
        if (tf.is_open()) {
            std::string line;
            while (std::getline(tf, line)) {
                if (line.empty() || line[0] == '#') continue;
                try { 
                    trains.push_back(Train::deserializeBase(line)); 
                } catch(const std::exception& e) {
                    std::cerr << "Warning: Skipping corrupt train data: " << e.what() << "\n";
                }
            }
            tf.close();
        }

        // If no trains loaded, generate initial data
        if (trains.empty()) {
            trains = generateInitialData();
            for (auto &t : trains) {
                t.initializeAvailability(dates, gen, slp, ac);
            }
            saveTrains(trains, gen, slp, ac, dates);
            return trains;
        }

        // CRITICAL FIX: Initialize availability FIRST with default values
        // This ensures all dates have full capacity as baseline
        for (auto &t : trains) {
            t.initializeAvailability(dates, gen, slp, ac);
        }
        
        // THEN apply the overrides from availability.txt
        // This restores the actual reserved seat counts from previous sessions
        loadAvailabilityOverrides(trains);
        
        return trains;
    }

    // ============================================
    // TRAIN SAVING (with atomic writes)
    // ============================================
    
    void saveTrains(const std::vector<Train>& trains, int gen, int slp, int ac, 
                   const std::vector<std::string>& dates) {
        // Save train base data
        saveTrainsAtomic(trains);
        
        // Save availability data
        saveAvailabilityAtomic(trains, dates);
    }

    // ============================================
    // BOOKING LOADING
    // ============================================
    
    LinkedList<Booking> loadBookings() {
        LinkedList<Booking> list;
        std::ifstream bf(Config::BOOKINGS_FILE);
        
        if (!bf.is_open()) {
            return list; // Return empty list if file doesn't exist
        }
        
        std::string line;
        int lineNumber = 0;
        
        while (std::getline(bf, line)) {
            lineNumber++;
            if (line.empty() || line[0] == '#') continue;
            
            try { 
                list.add(Booking::deserialize(line)); 
            } catch(const std::exception& e) {
                std::cerr << "Warning: Skipping corrupt booking at line " 
                          << lineNumber << ": " << e.what() << "\n";
            }
        }
        bf.close();
        
        return list;
    }

    // ============================================
    // BOOKING SAVING (with atomic writes)
    // ============================================
    
    void saveBookings(const LinkedList<Booking>& bookings) {
        saveBookingsAtomic(bookings);
    }

private:
    // ============================================
    // ATOMIC FILE OPERATIONS
    // ============================================
    
    /**
     * Save trains atomically (write to temp file, then rename)
     * Prevents data loss if application crashes during write
     */
    void saveTrainsAtomic(const std::vector<Train>& trains) {
        std::string tempFile = Config::TRAINS_FILE + ".tmp";
        
        try {
            // Write to temporary file
            std::ofstream tf(tempFile);
            if (!tf.is_open()) {
                throw FileException("Failed to create temporary file", tempFile);
            }
            
            tf << "# Railway Reservation System - Train Data\n";
            tf << "# Format: trainNum|name|source|dest|srcState|dstState|distKM|schedule|depTime|arrTime|duration\n";
            tf << "# Generated: " << getCurrentTimestamp() << "\n";
            
            for (const auto &t : trains) {
                tf << t.serializeBase() << "\n";
            }
            
            tf.close();
            
            // Create backup of existing file
            createBackup(Config::TRAINS_FILE);
            
            // Atomic rename (replaces old file)
            if (std::rename(tempFile.c_str(), Config::TRAINS_FILE.c_str()) != 0) {
                throw FileException("Failed to rename temporary file", tempFile);
            }
            
        } catch (const std::exception& e) {
            // Clean up temp file if it exists
            UNLINK(tempFile.c_str());
            throw;
        }
    }
    
    /**
     * Save availability atomically
     */
    void saveAvailabilityAtomic(const std::vector<Train>& trains, 
                               const std::vector<std::string>& dates) {
        std::string tempFile = Config::AVAILABILITY_FILE + ".tmp";
        
        try {
            std::ofstream af(tempFile);
            if (!af.is_open()) {
                throw FileException("Failed to create temporary file", tempFile);
            }
            
            af << "# Railway Reservation System - Seat Availability\n";
            af << "# Format: trainNum|date|class|availableSeats\n";
            af << "# Generated: " << getCurrentTimestamp() << "\n";
            
            for (const auto &t : trains) {
                for (const auto &d : dates) {
                    if (!t.getSchedule().runsOn(d)) continue;
                    
                    for (auto sc : {SeatClass::GENERAL, SeatClass::SLEEPER, SeatClass::AC}) {
                        af << t.getTrainNumber() << "|" 
                           << d << "|" 
                           << seatClassToString(sc) << "|" 
                           << t.getAvailableSeats(d, sc) << "\n";
                    }
                }
            }
            
            af.close();
            
            // Create backup
            createBackup(Config::AVAILABILITY_FILE);
            
            // Atomic rename
            if (std::rename(tempFile.c_str(), Config::AVAILABILITY_FILE.c_str()) != 0) {
                throw FileException("Failed to rename temporary file", tempFile);
            }
            
        } catch (const std::exception& e) {
            UNLINK(tempFile.c_str());
            throw;
        }
    }
    
    /**
     * Save bookings atomically
     */
    void saveBookingsAtomic(const LinkedList<Booking>& bookings) {
        std::string tempFile = Config::BOOKINGS_FILE + ".tmp";
        
        try {
            std::ofstream bf(tempFile);
            if (!bf.is_open()) {
                throw FileException("Failed to create temporary file", tempFile);
            }
            
            bf << "# Railway Reservation System - Booking Data\n";
            bf << "# Format: PNR|trainNum|date|class|fare|active|status|passengers|fareBreakdown\n";
            bf << "# Generated: " << getCurrentTimestamp() << "\n";
            
            for (const auto &b : bookings.getAll()) {
                bf << b.serialize() << "\n";
            }
            
            bf.close();
            
            // Create backup
            createBackup(Config::BOOKINGS_FILE);
            
            // Atomic rename
            if (std::rename(tempFile.c_str(), Config::BOOKINGS_FILE.c_str()) != 0) {
                throw FileException("Failed to rename temporary file", tempFile);
            }
            
        } catch (const std::exception& e) {
            UNLINK(tempFile.c_str());
            throw;
        }
    }

    // ============================================
    // BACKUP MANAGEMENT
    // ============================================
    
    /**
     * Create numbered backup of file (keeps last MAX_BACKUPS versions)
     */
    void createBackup(const std::string& filename) {
        // Check if original file exists
        if (ACCESS(filename.c_str(), 0) != 0) {
            return; // No file to backup
        }
        
        // Rotate existing backups
        for (int i = MAX_BACKUPS - 1; i >= 1; --i) {
            std::string oldBackup = filename + ".backup" + std::to_string(i);
            std::string newBackup = filename + ".backup" + std::to_string(i + 1);
            
            if (ACCESS(oldBackup.c_str(), 0) == 0) {
                std::rename(oldBackup.c_str(), newBackup.c_str());
            }
        }
        
        // Create new backup
        std::string backup1 = filename + ".backup1";
        
        // Copy file to backup
        std::ifstream src(filename, std::ios::binary);
        std::ofstream dst(backup1, std::ios::binary);
        
        if (src.is_open() && dst.is_open()) {
            dst << src.rdbuf();
        }
        
        src.close();
        dst.close();
    }

    // ============================================
    // AVAILABILITY LOADING
    // ============================================
    
    /**
     * Load availability overrides from file
     * This applies the actual reserved seat counts on top of initialized capacity
     */
    void loadAvailabilityOverrides(std::vector<Train>& trains) {
        std::ifstream af(Config::AVAILABILITY_FILE);
        
        if (!af.is_open()) {
            return; // No availability file, use defaults
        }
        
        std::string line;
        int lineNumber = 0;
        
        while (std::getline(af, line)) {
            lineNumber++;
            if (line.empty() || line[0] == '#') continue;
            
            try {
                // Format: trainNum|date|class|avail
                std::stringstream ss(line);
                std::string tNumS, date, clsS, availS;
                
                std::getline(ss, tNumS, '|');
                std::getline(ss, date, '|');
                std::getline(ss, clsS, '|');
                std::getline(ss, availS, '|');

                int tNum = std::stoi(tNumS);
                int targetAvail = std::stoi(availS);
                SeatClass sc = stringToSeatClass(clsS);
                
                // Find the train and apply the override
                for (auto &t : trains) {
                    if (t.getTrainNumber() == tNum) {
                        // Get current availability (which was just initialized to full)
                        int currentAvail = t.getAvailableSeats(date, sc);
                        
                        // Calculate how many seats have been reserved
                        int seatsToReserve = currentAvail - targetAvail;
                        
                        // Apply the reservation to bring it down to the target
                        if (seatsToReserve > 0) {
                            t.reserveSeats(date, sc, seatsToReserve);
                        }
                        break;
                    }
                }
            } catch (const std::exception& e) {
                std::cerr << "Warning: Skipping corrupt availability data at line " 
                          << lineNumber << ": " << e.what() << "\n";
            }
        }
        
        af.close();
    }

    // ============================================
    // INITIAL DATA GENERATION
    // ============================================
    
    /**
     * Generate initial train data
     * NOTE: Only 5 trains included for brevity - add more later
     */
    std::vector<Train> generateInitialData() {
        std::vector<Train> trains;
        
        std::cout << "📂 Generating initial train database...\n";

        // ============================================
        // ADDITIONAL 100 TRAINS (Alphabetical A-Z)
        // ============================================

        // A
        trains.emplace_back(13001, "Ahmedabad Mail", "Ahmedabad", "Mumbai", "GJ", "MH", 491, Schedule({"Daily"}), "09:00 PM", "06:30 AM", "9h 30m");
        trains.emplace_back(13002, "Ajmer Express", "Ajmer", "Delhi", "RJ", "DL", 443, Schedule({"Daily"}), "08:15 PM", "05:30 AM", "9h 15m");
        trains.emplace_back(13003, "Allahabad Express", "Allahabad", "Mumbai", "UP", "MH", 1349, Schedule({"Daily"}), "07:30 PM", "09:45 AM", "26h 15m");
        trains.emplace_back(13004, "Amritsar Express", "Amritsar", "Delhi", "PB", "DL", 448, Schedule({"Daily"}), "06:00 PM", "11:30 PM", "5h 30m");
        trains.emplace_back(13005, "Andhra Express", "Vijayawada", "Delhi", "AP", "DL", 1783, Schedule({"Daily"}), "06:30 PM", "08:45 AM", "26h 15m");
        trains.emplace_back(13006, "Assam Mail", "Guwahati", "Dibrugarh", "AS", "AS", 450, Schedule({"Daily"}), "09:00 PM", "08:00 AM", "11h 00m");
        trains.emplace_back(13007, "Avadh Express", "Lucknow", "Delhi", "UP", "DL", 512, Schedule({"Daily"}), "10:30 PM", "07:15 AM", "8h 45m");

        // B
        trains.emplace_back(13008, "Bangalore Express", "Bangalore", "Chennai", "KA", "TN", 362, Schedule({"Daily"}), "11:00 PM", "06:30 AM", "7h 30m");
        trains.emplace_back(13009, "Bhopal Express", "Bhopal", "Delhi", "MP", "DL", 708, Schedule({"Daily"}), "07:15 PM", "06:00 AM", "10h 45m");
        trains.emplace_back(13010, "Bihar Sampark", "Patna", "Delhi", "BR", "DL", 1004, Schedule({"Daily"}), "08:30 PM", "11:45 AM", "15h 15m");
        trains.emplace_back(13011, "Bombay Mail", "Mumbai", "Chennai", "MH", "TN", 1280, Schedule({"Daily"}), "08:45 PM", "05:30 PM", "20h 45m");

        // C
        trains.emplace_back(13012, "Calcutta Mail", "Kolkata", "Delhi", "WB", "DL", 1445, Schedule({"Daily"}), "07:30 PM", "10:45 AM", "15h 15m");
        trains.emplace_back(13013, "Chandigarh Express", "Chandigarh", "Mumbai", "CH", "MH", 1802, Schedule({"Daily"}), "08:15 PM", "08:30 PM", "24h 15m");
        trains.emplace_back(13014, "Chennai Express", "Chennai", "Delhi", "TN", "DL", 2183, Schedule({"Daily"}), "06:30 PM", "05:45 AM", "35h 15m");
        trains.emplace_back(13015, "Coromandel Express", "Chennai", "Howrah", "TN", "WB", 1663, Schedule({"Daily"}), "08:30 AM", "10:45 AM", "26h 15m");

        // D
        trains.emplace_back(12123,"Deccan Queen","Pune","Mumbai","MH","MH",192,Schedule({"Daily"}),"07:15 AM","10:45 AM","3h 30m");
        trains.emplace_back(13016, "Dakshin Express", "Delhi", "Hyderabad", "DL", "TS", 1671, Schedule({"Daily"}), "09:30 PM", "08:45 PM", "23h 15m");
        trains.emplace_back(13017, "Dadar Express", "Dadar", "Ahmedabad", "MH", "GJ", 493, Schedule({"Daily"}), "10:00 PM", "08:30 AM", "10h 30m");
        trains.emplace_back(13018, "Dehradun Express", "Dehradun", "Delhi", "UK", "DL", 305, Schedule({"Daily"}), "10:15 PM", "05:30 AM", "7h 15m");
        trains.emplace_back(13019, "Delhi Express", "Delhi", "Kolkata", "DL", "WB", 1445, Schedule({"Daily"}), "05:30 PM", "08:45 AM", "15h 15m");
        trains.emplace_back(13020, "Dibrugarh Express", "Dibrugarh", "Delhi", "AS", "DL", 2450, Schedule({"Tue","Thu"}), "09:00 PM", "08:15 PM", "47h 15m");
        trains.emplace_back(13021, "Doon Express", "Dehradun", "Howrah", "UK", "WB", 1677, Schedule({"Daily"}), "11:30 PM", "06:45 PM", "19h 15m");

        // E
        trains.emplace_back(13022, "East Coast Express", "Howrah", "Chennai", "WB", "TN", 1661, Schedule({"Daily"}), "07:45 PM", "10:30 AM", "26h 45m");
        trains.emplace_back(13023, "Ernakulam Express", "Ernakulam", "Delhi", "KL", "DL", 2926, Schedule({"Daily"}), "12:30 PM", "11:45 AM", "47h 15m");

        // F
        trains.emplace_back(13024, "Falaknuma Express", "Secunderabad", "Howrah", "TS", "WB", 1545, Schedule({"Daily"}), "08:15 PM", "07:30 AM", "35h 15m");
        trains.emplace_back(13025, "Flying Ranee", "Mumbai", "Surat", "MH", "GJ", 266, Schedule({"Daily"}), "05:15 AM", "09:45 AM", "4h 30m");

        // G
        trains.emplace_back(12859,"Gitanjali Express","Mumbai","Kolkata","MH","WB",1968,Schedule({"Daily"}),"12:15 PM","06:30 AM","18h 15m");
        trains.emplace_back(12615,"Grand Trunk Exp","Chennai","Delhi","TN","DL",2182,Schedule({"Daily"}),"11:30 PM","06:45 AM","31h 15m");
        trains.emplace_back(13026, "Ganga Kaveri Exp", "Varanasi", "Chennai", "UP", "TN", 2016, Schedule({"Daily"}), "09:30 AM", "07:45 PM", "34h 15m");
        trains.emplace_back(13027, "Goa Express", "Delhi", "Goa", "DL", "GA", 2065, Schedule({"Daily"}), "03:00 PM", "04:15 PM", "25h 15m");
        trains.emplace_back(13028, "Golden Temple", "Mumbai", "Amritsar", "MH", "PB", 1897, Schedule({"Daily"}), "06:45 PM", "12:00 PM", "41h 15m");
        trains.emplace_back(13029, "Grand Trunk Express", "Delhi", "Chennai", "DL", "TN", 2180, Schedule({"Daily"}), "07:30 AM", "06:45 PM", "35h 15m");
        trains.emplace_back(13030, "Gujarat Express", "Ahmedabad", "Delhi", "GJ", "DL", 943, Schedule({"Daily"}), "08:20 PM", "01:35 PM", "17h 15m");
        trains.emplace_back(13031, "Guwahati Express", "Delhi", "Guwahati", "DL", "AS", 1900, Schedule({"Daily"}), "11:45 AM", "08:30 AM", "44h 45m");
        trains.emplace_back(13032, "Gymkhana Express", "Mumbai", "Pune", "MH", "MH", 192, Schedule({"Daily"}), "06:10 AM", "09:40 AM", "3h 30m");

        // H
        trains.emplace_back(13033, "Hatia Express", "Hatia", "Delhi", "JH", "DL", 1324, Schedule({"Daily"}), "07:15 PM", "12:30 PM", "17h 15m");
        trains.emplace_back(13034, "Himgiri Express", "Howrah", "Jammu", "WB", "JK", 2090, Schedule({"Daily"}), "06:35 PM", "11:45 PM", "41h 10m");
        trains.emplace_back(13035, "Howrah Express", "Howrah", "Mumbai", "WB", "MH", 2014, Schedule({"Daily"}), "06:15 PM", "11:30 AM", "29h 15m");
        trains.emplace_back(13036, "Humsafar Express", "Delhi", "Bangalore", "DL", "KA", 2372, Schedule({"Tue","Fri"}), "09:30 PM", "10:45 PM", "37h 15m");
        trains.emplace_back(13037, "Hussainsagar Exp", "Chennai", "Hyderabad", "TN", "TS", 626, Schedule({"Daily"}), "05:50 PM", "06:35 AM", "12h 45m");
        trains.emplace_back(13038, "Hyderabad Express", "Mumbai", "Hyderabad", "MH", "TS", 711, Schedule({"Daily"}), "09:45 PM", "01:30 PM", "15h 45m");

        // I
        trains.emplace_back(13039, "Indore Express", "Indore", "Delhi", "MP", "DL", 828, Schedule({"Daily"}), "06:35 PM", "08:15 AM", "13h 40m");
        trains.emplace_back(13040, "Intercity Express", "Delhi", "Jaipur", "DL", "RJ", 305, Schedule({"Daily"}), "06:05 AM", "10:30 AM", "4h 25m");

        // J
        trains.emplace_back(13041, "Jaipur Express", "Jaipur", "Mumbai", "RJ", "MH", 1179, Schedule({"Daily"}), "06:15 PM", "08:30 AM", "26h 15m");
        trains.emplace_back(13042, "Jallianwala Exp", "Amritsar", "Howrah", "PB", "WB", 2053, Schedule({"Daily"}), "10:20 PM", "06:35 AM", "32h 15m");
        trains.emplace_back(13043, "Jammu Mail", "Jammu", "Delhi", "JK", "DL", 575, Schedule({"Daily"}), "06:15 PM", "04:15 AM", "10h 00m");
        trains.emplace_back(13044, "Janshatabdi Exp", "Delhi", "Lucknow", "DL", "UP", 512, Schedule({"Daily"}), "06:10 AM", "02:10 PM", "8h 00m");
        trains.emplace_back(13045, "Jodhpur Express", "Jodhpur", "Delhi", "RJ", "DL", 625, Schedule({"Daily"}), "05:30 PM", "06:45 AM", "13h 15m");

        // K
        trains.emplace_back(13046, "Kalka Mail", "Kalka", "Howrah", "HR", "WB", 1654, Schedule({"Daily"}), "11:35 PM", "11:45 PM", "24h 10m");
        trains.emplace_back(13047, "Kamayani Express", "Mumbai", "Varanasi", "MH", "UP", 1538, Schedule({"Daily"}), "03:40 PM", "08:30 PM", "28h 50m");
        trains.emplace_back(13048, "Kanchenjunga Exp", "Sealdah", "Dibrugarh", "WB", "AS", 1649, Schedule({"Daily"}), "12:35 PM", "08:30 AM", "43h 55m");
        trains.emplace_back(13049, "Karnataka Express", "Bangalore", "Delhi", "KA", "DL", 2400, Schedule({"Daily"}), "07:30 PM", "08:45 AM", "37h 15m");
        trains.emplace_back(13050, "Kashmir Express", "Jammu", "Bandra", "JK", "MH", 2076, Schedule({"Daily"}), "10:15 AM", "08:30 AM", "46h 15m");
        trains.emplace_back(13051, "Kerala Express", "Delhi", "Trivandrum", "DL", "KL", 3056, Schedule({"Daily"}), "11:00 AM", "05:30 PM", "54h 30m");
        trains.emplace_back(13052, "Kochuveli Express", "Kochuveli", "Mumbai", "KL", "MH", 1558, Schedule({"Daily"}), "01:15 PM", "09:45 PM", "32h 30m");
        trains.emplace_back(13053, "Konark Express", "Puri", "Delhi", "OR", "DL", 1822, Schedule({"Daily"}), "09:20 PM", "09:35 AM", "36h 15m");
        trains.emplace_back(13054, "Kota Express", "Kota", "Mumbai", "RJ", "MH", 1148, Schedule({"Daily"}), "08:55 PM", "01:30 PM", "16h 35m");
        trains.emplace_back(13055, "Kumbh Express", "Allahabad", "Delhi", "UP", "DL", 638, Schedule({"Daily"}), "07:35 PM", "06:15 AM", "10h 40m");

        // L
        trains.emplace_back(13056, "Link Express", "Chennai", "Bangalore", "TN", "KA", 362, Schedule({"Daily"}), "10:30 PM", "05:00 AM", "6h 30m");
        trains.emplace_back(13057, "Lucknow Express", "Lucknow", "Mumbai", "UP", "MH", 1455, Schedule({"Daily"}), "11:00 PM", "04:30 AM", "29h 30m");
        trains.emplace_back(13058, "Lucknow Mail", "Lucknow", "Delhi", "UP", "DL", 512, Schedule({"Daily"}), "10:15 PM", "06:45 AM", "8h 30m");

        // M
        trains.emplace_back(12951, "Mumbai Rajdhani","Mumbai", "Delhi","MH","DL",1384,Schedule({"Daily"}),"06:30 AM","10:45 PM","16h 15m");
        trains.emplace_back(13059, "Madgaon Express", "Madgaon", "Mumbai", "GA", "MH", 580, Schedule({"Daily"}), "07:15 AM", "07:00 PM", "11h 45m");
        trains.emplace_back(13060, "Madras Mail", "Chennai", "Delhi", "TN", "DL", 2183, Schedule({"Daily"}), "11:30 PM", "06:45 AM", "31h 15m");
        trains.emplace_back(13061, "Magadh Express", "Patna", "Delhi", "BR", "DL", 1004, Schedule({"Daily"}), "07:40 PM", "11:55 AM", "16h 15m");
        trains.emplace_back(13062, "Mahabodhi Exp", "Gaya", "Delhi", "BR", "DL", 1096, Schedule({"Daily"}), "09:50 PM", "03:30 PM", "17h 40m");
        trains.emplace_back(13063, "Malwa Express", "Indore", "Jammu", "MP", "JK", 1687, Schedule({"Daily"}), "06:05 PM", "10:45 PM", "28h 40m");
        trains.emplace_back(13064, "Manas Rhino Exp", "Guwahati", "Chennai", "AS", "TN", 3450, Schedule({"Wed"}), "11:40 AM", "08:45 PM", "57h 05m");
        trains.emplace_back(13065, "Mandovi Express", "Mumbai", "Goa", "MH", "GA", 580, Schedule({"Daily"}), "07:10 AM", "06:55 PM", "11h 45m");
        trains.emplace_back(13066, "Mangala Express", "Delhi", "Mangalore", "DL", "KA", 2640, Schedule({"Tue","Fri"}), "09:15 AM", "08:30 PM", "35h 15m");
        trains.emplace_back(13067, "Mewar Express", "Udaipur", "Delhi", "RJ", "DL", 705, Schedule({"Daily"}), "06:45 PM", "08:00 AM", "13h 15m");
        trains.emplace_back(13068, "Mumbai Express", "Mumbai", "Ahmedabad", "MH", "GJ", 491, Schedule({"Daily"}), "06:45 AM", "02:15 PM", "7h 30m");
        trains.emplace_back(13069, "Mysore Express", "Mysore", "Chennai", "KA", "TN", 498, Schedule({"Daily"}), "09:00 PM", "06:45 AM", "9h 45m");

        // N
        trains.emplace_back(13070, "Nagpur Express", "Nagpur", "Mumbai", "MH", "MH", 821, Schedule({"Daily"}), "05:15 PM", "05:00 AM", "11h 45m");
        trains.emplace_back(13071, "Nashik Express", "Nashik", "Mumbai", "MH", "MH", 180, Schedule({"Daily"}), "06:30 AM", "10:15 AM", "3h 45m");
        trains.emplace_back(13072, "Navjeevan Express", "Ahmedabad", "Chennai", "GJ", "TN", 1990, Schedule({"Daily"}), "08:45 PM", "09:30 AM", "36h 45m");
        trains.emplace_back(13073, "Neelachal Express", "Puri", "Delhi", "OR", "DL", 1807, Schedule({"Daily"}), "10:15 PM", "05:30 AM", "31h 15m");
        trains.emplace_back(13074, "Nizamuddin Exp", "Delhi", "Hyderabad", "DL", "TS", 1672, Schedule({"Daily"}), "05:15 PM", "05:30 PM", "24h 15m");

        // O
        trains.emplace_back(13075, "Okha Express", "Okha", "Ahmedabad", "GJ", "GJ", 454, Schedule({"Daily"}), "10:30 PM", "09:15 AM", "10h 45m");
        trains.emplace_back(13076, "Orissa Express", "Bhubaneswar", "Delhi", "OR", "DL", 1755, Schedule({"Daily"}), "07:45 PM", "08:00 AM", "36h 15m");

        // P
        trains.emplace_back(13077, "Paschim Express", "Mumbai", "Amritsar", "MH", "PB", 1896, Schedule({"Daily"}), "04:45 PM", "09:30 AM", "40h 45m");
        trains.emplace_back(13078, "Patna Express", "Patna", "Delhi", "BR", "DL", 1000, Schedule({"Daily"}), "06:15 PM", "10:30 AM", "16h 15m");
        trains.emplace_back(13079, "Pawan Express", "Chapra", "Delhi", "BR", "DL", 1063, Schedule({"Daily"}), "08:35 PM", "02:50 PM", "18h 15m");
        trains.emplace_back(13080, "Poorva Express", "Howrah", "Delhi", "WB", "DL", 1441, Schedule({"Daily"}), "03:50 PM", "08:35 AM", "16h 45m");
        trains.emplace_back(13081, "Prashanti Express", "Bangalore", "Dhanbad", "KA", "JH", 2175, Schedule({"Wed"}), "09:45 PM", "05:30 AM", "31h 45m");
        trains.emplace_back(13082, "Pu mExpress", "Pune", "Delhi", "MH", "DL", 1524, Schedule({"Daily"}), "07:35 AM", "09:20 AM", "25h 45m");
        trains.emplace_back(13083, "Punjab Mail", "Mumbai", "Firozpur", "MH", "PB", 1925, Schedule({"Daily"}), "09:45 PM", "06:30 AM", "32h 45m");
        trains.emplace_back(13084, "Puri Express", "Puri", "Howrah", "OR", "WB", 502, Schedule({"Daily"}), "10:00 PM", "06:30 AM", "8h 30m");
        trains.emplace_back(13085, "Purushottam Exp", "Puri", "Delhi", "OR", "DL", 1807, Schedule({"Daily"}), "10:30 PM", "06:45 AM", "32h 15m");

        // R
        trains.emplace_back(13086, "Rajdhani Express", "Mumbai", "Delhi", "MH", "DL", 1384, Schedule({"Daily"}), "04:50 PM", "08:35 AM", "15h 45m");
        trains.emplace_back(13087, "Rajkot Express", "Rajkot", "Mumbai", "GJ", "MH", 943, Schedule({"Daily"}), "07:30 PM", "01:00 PM", "17h 30m");
        trains.emplace_back(13088, "Rameswaram Exp", "Rameswaram", "Chennai", "TN", "TN", 650, Schedule({"Daily"}), "09:30 PM", "09:00 AM", "11h 30m");
        trains.emplace_back(13089, "Raptisagar Exp", "Gorakhpur", "Mumbai", "UP", "MH", 1710, Schedule({"Daily"}), "11:30 AM", "04:45 PM", "29h 15m");
        trains.emplace_back(12107,"Rajdhani Express","Delhi","Mumbai","DL","MH",1384,Schedule({"Daily"}),"05:40 PM","08:55 AM","15h 15m");

        // S
        trains.emplace_back(12009, "Shatabdi Express","Mumbai","Ahmedabad","MH","GJ",492,Schedule({"Mon","Tue","Wed","Thu","Fri","Sat"}),"05:45 AM","02:15 PM","8h 30m" );
        trains.emplace_back(13090, "Sabarimala Exp", "Bangalore", "Ernakulam", "KA", "KL", 565, Schedule({"Daily"}), "09:30 PM", "08:15 AM", "10h 45m");
        trains.emplace_back(13091, "Sampark Kranti", "Delhi", "Mumbai", "DL", "MH", 1384, Schedule({"Daily"}), "11:00 AM", "01:30 AM", "14h 30m");
        trains.emplace_back(13092, "Sanghamitra Exp", "Bangalore", "Patna", "KA", "BR", 2540, Schedule({"Fri"}), "06:00 PM", "09:45 AM", "39h 45m");
        trains.emplace_back(13093, "Seemanchal Exp", "Jogbani", "Delhi", "BR", "DL", 1327, Schedule({"Daily"}), "02:10 PM", "08:25 AM", "18h 15m");
        trains.emplace_back(13094, "Shatabdi Express", "Delhi", "Chandigarh", "DL", "CH", 244, Schedule({"Daily"}), "07:20 AM", "11:15 AM", "3h 55m");
        trains.emplace_back(13095, "Swaraj Express", "Nagpur", "Jabalpur", "MH", "MP", 350, Schedule({"Daily"}), "06:00 PM", "12:00 AM", "6h 00m");
        trains.emplace_back(13120, "Swarna Jayanti Exp", "Delhi", "Trivandrum", "DL", "KL", 3031, Schedule({"Daily"}), "05:00 PM", "08:30 PM", "55h 30m");
        trains.emplace_back(13121, "Siliguri Express", "Siliguri", "Delhi", "WB", "DL", 1500, Schedule({"Daily"}), "09:00 PM", "09:15 AM", "36h 15m");
        trains.emplace_back(13122, "Sindhudurg Exp", "Mumbai", "Goa", "MH", "GA", 580, Schedule({"Daily"}), "06:00 AM", "06:00 PM", "12h 00m");
        trains.emplace_back(13123, "Sultanpur Express", "Sultanpur", "Delhi", "UP", "DL", 614, Schedule({"Daily"}), "08:00 PM", "05:15 AM", "9h 15m");
        trains.emplace_back(13124, "Surat Express", "Surat", "Mumbai", "GJ", "MH", 263, Schedule({"Daily"}), "07:30 AM", "11:15 AM", "3h 45m");
        trains.emplace_back(13125, "Swatantrata Sainani", "Delhi", "Katra", "DL", "JK", 654, Schedule({"Daily"}), "04:00 PM", "10:30 PM", "6h 30m");
        trains.emplace_back(13126, "Sahyadri Express", "Mumbai", "Pune", "MH", "MH", 192, Schedule({"Daily"}), "05:00 PM", "08:30 PM", "3h 30m");
        trains.emplace_back(13127, "Sangam Express", "Prayagraj", "Delhi", "UP", "DL", 634, Schedule({"Daily"}), "09:15 PM", "06:00 AM", "8h 45m");
        trains.emplace_back(13128, "Satabdi Express", "Chennai", "Bangalore", "TN", "KA", 362, Schedule({"Daily"}), "06:00 AM", "12:30 PM", "6h 30m");
        trains.emplace_back(13129, "Saptagiri Express", "Chennai", "Tirupati", "TN", "AP", 134, Schedule({"Daily"}), "07:00 PM", "10:30 PM", "3h 30m");
        trains.emplace_back(13130, "Saurashtra Exp", "Mumbai", "Rajkot", "MH", "GJ", 943, Schedule({"Daily"}), "08:00 PM", "01:30 PM", "17h 30m");
        trains.emplace_back(13131, "Shalimar Express", "Delhi", "Howrah", "DL", "WB", 1445, Schedule({"Daily"}), "10:00 PM", "01:15 PM", "15h 15m");
        trains.emplace_back(13132, "Shiv Ganga Exp", "Varanasi", "Mumbai", "UP", "MH", 1538, Schedule({"Daily"}), "05:00 PM", "10:45 PM", "29h 45m");
        trains.emplace_back(13133, "Shivnath Express", "Raipur", "Delhi", "CG", "DL", 1280, Schedule({"Daily"}), "09:30 PM", "11:45 AM", "26h 15m");
        trains.emplace_back(13134, "Shornur Exp", "Shornur", "Chennai", "KL", "TN", 708, Schedule({"Daily"}), "08:15 PM", "06:30 AM", "10h 15m");
        trains.emplace_back(13135, "Silambu Express", "Chennai", "Rameswaram", "TN", "TN", 650, Schedule({"Daily"}), "06:00 PM", "05:30 AM", "11h 30m");
        trains.emplace_back(13136, "Sindhu Express", "Mumbai", "Delhi", "MH", "DL", 1384, Schedule({"Daily"}), "05:30 PM", "09:15 AM", "15h 45m");
        trains.emplace_back(13138, "Simlipal Exp", "Howrah", "Jamshedpur", "WB", "JH", 266, Schedule({"Daily"}), "07:30 AM", "12:30 PM", "5h 00m");

        // T
        trains.emplace_back(13096, "Tamil Nadu Exp", "Chennai", "Delhi", "TN", "DL", 2183, Schedule({"Daily"}), "07:15 PM", "07:30 AM", "36h 15m");
        trains.emplace_back(13097, "Tejas Express", "Mumbai", "Goa", "MH", "GA", 580, Schedule({"Mon","Wed","Fri"}), "05:00 AM", "05:00 PM", "12h 00m");
        trains.emplace_back(13098, "Telangana Exp", "Hyderabad", "Delhi", "TS", "DL", 1672, Schedule({"Daily"}), "07:30 PM", "07:45 AM", "36h 15m");
        trains.emplace_back(13099, "Thiruvanantha Exp", "Trivandrum", "Chennai", "KL", "TN", 920, Schedule({"Daily"}), "03:30 PM", "09:00 AM", "17h 30m");
        trains.emplace_back(13100, "Trivandrum Mail", "Trivandrum", "Delhi", "KL", "DL", 3149, Schedule({"Daily"}), "11:45 AM", "11:30 AM", "47h 45m");
        
        // U-Z
        trains.emplace_back(13101, "Udyan Express", "Bangalore", "Mumbai", "KA", "MH", 1022, Schedule({"Daily"}), "08:05 PM", "07:40 AM", "23h 35m");
        trains.emplace_back(13102, "Utkal Express", "Puri", "Haridwar", "OR", "UK", 1896, Schedule({"Daily"}), "11:25 PM", "07:15 AM", "31h 50m");
        trains.emplace_back(13103, "Vande Bharat", "Delhi", "Varanasi", "DL", "UP", 769, Schedule({"Daily"}), "06:00 AM", "02:00 PM", "8h 00m");
        trains.emplace_back(13104, "Varanasi Express", "Varanasi", "Delhi", "UP", "DL", 769, Schedule({"Daily"}), "06:50 PM", "06:30 AM", "11h 40m");
        trains.emplace_back(13105, "Vivek Express", "Dibrugarh", "Kanyakumari", "AS", "TN", 4273, Schedule({"Sat"}), "03:00 PM", "05:30 PM", "74h 30m");
        trains.emplace_back(13106, "Yamuna Express", "Delhi", "Agra", "DL", "UP", 195, Schedule({"Daily"}), "05:00 PM", "08:30 PM", "3h 30m");
        trains.emplace_back(13107, "Yeshvantpur Exp", "Bangalore", "Delhi", "KA", "DL", 2372, Schedule({"Mon","Thu"}), "10:00 PM", "11:15 PM", "37h 15m");
        trains.emplace_back(13108, "Ziyarat Express", "Jammu", "Rajkot", "JK", "GJ", 2082, Schedule({"Tue"}), "08:00 AM", "09:30 PM", "37h 30m");
        trains.emplace_back(13109, "Zonal Express", "Chennai", "Mumbai", "TN", "MH", 1280, Schedule({"Daily"}), "07:00 PM", "07:30 AM", "12h 30m");
        trains.emplace_back(13110, "Zojila Express", "Delhi", "Srinagar", "DL", "JK", 661, Schedule({"Daily"}), "09:00 PM", "09:30 AM", "12h 30m");
        trains.emplace_back(13111, "Zamindar Express", "Howrah", "Mumbai", "WB", "MH", 2014, Schedule({"Daily"}), "05:00 PM", "10:15 AM", "29h 15m");
        trains.emplace_back(13112, "Zenith Express", "Pune", "Delhi", "MH", "DL", 1524, Schedule({"Daily"}), "06:00 AM", "07:45 AM", "25h 45m");
        trains.emplace_back(13113, "Zebra Express", "Ahmedabad", "Chennai", "GJ", "TN", 1990, Schedule({"Daily"}), "09:00 PM", "09:45 AM", "36h 45m");
        trains.emplace_back(13114, "Zephyr Express", "Bangalore", "Patna", "KA", "BR", 2540, Schedule({"Fri"}), "07:00 PM", "10:45 AM", "39h 45m");
        trains.emplace_back(13115, "Zest Express", "Chennai", "Delhi", "TN", "DL", 2183, Schedule({"Daily"}), "08:15 PM", "08:30 AM", "36h 15m");
        trains.emplace_back(13116, "Zodiac Express", "Mumbai", "Goa", "MH", "GA", 580, Schedule({"Mon","Wed","Fri"}), "06:00 AM", "06:00 PM", "12h 00m");
        trains.emplace_back(13117, "Zion Express", "Hyderabad", "Delhi", "TS", "DL", 1672, Schedule({"Daily"}), "08:30 PM", "08:45 AM", "36h 15m");
        trains.emplace_back(13118, "Zaffran Express", "Trivandrum", "Chennai", "KL", "TN", 920, Schedule({"Daily"}), "04:30 PM", "10:00 AM", "17h 30m");
        trains.emplace_back(13119, "Zanzibar Express", "Delhi", "Varanasi", "DL", "UP", 769, Schedule({"Daily"}), "07:00 AM", "03:00 PM", "8h 00m");
        trains.emplace_back(13120, "Zambezi Express", "Dibrugarh", "Kanyakumari", "AS", "TN", 4273, Schedule({"Sat"}), "04:00 PM", "06:30 PM", "74h 30m");
        
        std::cout << "✅ Generated " << trains.size() << " trains.\n";
        return trains;
    }

    // ============================================
    // UTILITY METHODS
    // ============================================
    
    /**
     * Get current timestamp for file headers
     */
    std::string getCurrentTimestamp() const {
        std::time_t now = std::time(nullptr);
        std::tm tm{};
        
        #ifdef _WIN32
            localtime_s(&tm, &now);
        #else
            tm = *std::localtime(&now);
        #endif
        
        char buf[100];
        std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tm);
        return std::string(buf);
    }
    
    /**
     * Check if file exists
     */
    bool fileExists(const std::string& filename) const {
        return ACCESS(filename.c_str(), 0) == 0;
    }
    
    /**
     * Get file size
     */
    long getFileSize(const std::string& filename) const {
        std::ifstream file(filename, std::ios::binary | std::ios::ate);
        if (!file.is_open()) return -1;
        return static_cast<long>(file.tellg());
    }
};

} // namespace Railway

#endif