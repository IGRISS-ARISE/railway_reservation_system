#ifndef UTILS_HPP
#define UTILS_HPP

#include <string>
#include <algorithm>
#include <iostream>
#include <limits>
#include <vector>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <cmath>
#include <cctype>
#include "Exceptions.hpp"
#include "Constants.hpp"

namespace Railway {

class Utils {
public:
    // ============================================
    // SCREEN OPERATIONS
    // ============================================
    static void clearScreen() {
        #ifdef _WIN32
            system("cls");
        #else
            system("clear");
        #endif
    }

    static void pause() {
        std::cout << "\nPress ENTER to continue...";
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    }

    // ============================================
    // STRING OPERATIONS
    // ============================================
    static std::string trim(const std::string &s) {
        size_t start = s.find_first_not_of(" \t\n\r");
        if (start == std::string::npos) return "";
        size_t end = s.find_last_not_of(" \t\n\r");
        return s.substr(start, end - start + 1);
    }

    static std::string toLower(const std::string &s) {
        std::string r = s;
        std::transform(r.begin(), r.end(), r.begin(), ::tolower);
        return r;
    }

    static std::string toUpper(const std::string &s) {
        std::string r = s;
        std::transform(r.begin(), r.end(), r.begin(), ::toupper);
        return r;
    }

    static std::string sanitize(const std::string &s) {
        std::string result;
        for (char c : s) {
            // Remove dangerous characters for file storage and display
            if (c != '|' && c != '\n' && c != ':' && c != ',' && 
                c != '"' && c != '\'' && c != ';' && c != '\\') {
                result += c;
            }
        }
        return result;
    }

    // ============================================
    // INPUT VALIDATION HELPERS
    // ============================================
    
    // Validate passenger name (alphabets, spaces, hyphens only)
    static bool isValidPassengerName(const std::string &name) {
        if (name.empty()) return false;
        if (name.length() < Config::MIN_PASSENGER_NAME_LENGTH || 
            name.length() > Config::MAX_PASSENGER_NAME_LENGTH) {
            return false;
        }
        
        for (char c : name) {
            if (!std::isalpha(c) && c != ' ' && c != '-' && c != '.') {
                return false;
            }
        }
        return true;
    }
    
    // Validate age
    static bool isValidAge(int age) {
        return age >= Config::MIN_PASSENGER_AGE && age <= Config::MAX_PASSENGER_AGE;
    }
    
    // Validate train number
    static bool isValidTrainNumber(int trainNum) {
        return trainNum >= Config::MIN_TRAIN_NUMBER && trainNum <= Config::MAX_TRAIN_NUMBER;
    }

    // ============================================
    // ROBUST INPUT READING
    // ============================================
    
    // Read integer with validation
    static int readInt(const std::string &prompt, int minVal, int maxVal) {
        int val;
        while (true) {
            std::cout << prompt;
            std::string input;
            if (!std::getline(std::cin, input)) {
                throw InputException("Input stream failed");
            }
            
            input = trim(input);
            if (input.empty()) {
                std::cout << "❌ Input cannot be empty. Please try again.\n";
                continue;
            }
            
            try {
                size_t pos;
                val = std::stoi(input, &pos);
                
                // Check if entire string was consumed (no trailing garbage)
                if (pos != input.length()) {
                    std::cout << "❌ Invalid input. Please enter a valid number.\n";
                    continue;
                }
                
                if (val >= minVal && val <= maxVal) {
                    return val;
                }
                
                std::cout << "❌ Please enter a number between " << minVal 
                          << " and " << maxVal << ".\n";
            } catch (const std::exception&) {
                std::cout << "❌ Invalid input. Please enter a valid integer.\n";
            }
        }
    }

    // Read non-empty string
    static std::string readNonEmpty(const std::string &prompt) {
        while (true) {
            std::cout << prompt;
            std::string line;
            if (!std::getline(std::cin, line)) {
                throw InputException("Input stream failed");
            }
            line = trim(line);
            if (!line.empty()) {
                return line;
            }
            std::cout << "❌ This field cannot be empty.\n";
        }
    }
    
    // Read validated passenger name
    static std::string readPassengerName(const std::string &prompt) {
        while (true) {
            std::string name = readNonEmpty(prompt);
            name = sanitize(name);
            
            if (isValidPassengerName(name)) {
                return name;
            }
            
            std::cout << "❌ Invalid name. Use only letters, spaces, hyphens (2-" 
                      << Config::MAX_PASSENGER_NAME_LENGTH << " characters).\n";
        }
    }
    
    // Read validated age
    static int readAge(const std::string &prompt) {
        while (true) {
            int age = readInt(prompt, 0, 150);
            
            if (isValidAge(age)) {
                return age;
            }
            
            std::cout << "❌ Age must be between " << Config::MIN_PASSENGER_AGE 
                      << " and " << Config::MAX_PASSENGER_AGE << ".\n";
        }
    }

    // ============================================
    // DATE OPERATIONS (Fixed Exception Handling)
    // ============================================
    
    // Generate next N dates in YYYY-MM-DD format
    static std::vector<std::string> nextNDatesYYYYMMDD(int nDays) {
        std::vector<std::string> dates;
        std::time_t t = std::time(nullptr);
        
        for (int i = 0; i < nDays; ++i) {
            std::time_t ti = t + (i * 24 * 60 * 60);
            std::tm tm{};
            
            #ifdef _WIN32
                localtime_s(&tm, &ti);
            #else
                tm = *std::localtime(&ti);
            #endif
            
            char buf[11];
            std::strftime(buf, sizeof(buf), "%Y-%m-%d", &tm);
            dates.push_back(std::string(buf));
        }
        return dates;
    }

    // Get current date in YYYY-MM-DD format
    static std::string getCurrentDateYYYYMMDD() {
        std::time_t t = std::time(nullptr);
        std::tm tm{};
        
        #ifdef _WIN32
            localtime_s(&tm, &t);
        #else
            tm = *std::localtime(&t);
        #endif
        
        char buf[11];
        std::strftime(buf, sizeof(buf), "%Y-%m-%d", &tm);
        return std::string(buf);
    }

    // Get weekday index (0=Sun, 6=Sat) from date string - FIXED
    static int weekdayIndexFromDate(const std::string &dateStr) {
        std::tm tm = {};
        std::istringstream ss(dateStr);
        char dash;
        int year, month, day;
        
        if (!(ss >> year >> dash >> month >> dash >> day)) {
            throw DateException::invalidFormat(dateStr);
        }

        tm.tm_year = year - 1900;
        tm.tm_mon = month - 1;
        tm.tm_mday = day;
        tm.tm_hour = 12; // Avoid DST boundary issues
        
        std::time_t tt = std::mktime(&tm);
        if (tt == -1) {
            throw DateException("Failed to convert date", dateStr);
        }
        
        #ifdef _WIN32
            localtime_s(&tm, &tt);
        #else
            tm = *std::localtime(&tt);
        #endif
        
        return tm.tm_wday;
    }

    static std::string weekdayName(int idx) {
        static const char* names[] = {"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
        if (idx < 0 || idx > 6) {
            throw std::runtime_error("Invalid weekday index: " + std::to_string(idx));
        }
        return names[idx];
    }

    // Calculate days between two dates - FIXED
    static int daysBetweenDates(const std::string &date1, const std::string &date2) {
        std::tm tm1 = {}, tm2 = {};
        std::istringstream ss1(date1), ss2(date2);
        char dash;
        int year1, month1, day1, year2, month2, day2;
        
        if (!(ss1 >> year1 >> dash >> month1 >> dash >> day1)) {
            throw DateException::invalidFormat(date1);
        }
        if (!(ss2 >> year2 >> dash >> month2 >> dash >> day2)) {
            throw DateException::invalidFormat(date2);
        }

        tm1.tm_year = year1 - 1900;
        tm1.tm_mon = month1 - 1;
        tm1.tm_mday = day1;
        tm1.tm_hour = 12;
        
        tm2.tm_year = year2 - 1900;
        tm2.tm_mon = month2 - 1;
        tm2.tm_mday = day2;
        tm2.tm_hour = 12;
        
        std::time_t t1 = std::mktime(&tm1);
        std::time_t t2 = std::mktime(&tm2);
        
        if (t1 == -1) {
            throw DateException("Failed to convert date", date1);
        }
        if (t2 == -1) {
            throw DateException("Failed to convert date", date2);
        }
        
        double seconds = std::difftime(t2, t1);
        return static_cast<int>(std::round(seconds / (24 * 60 * 60)));
    }

    // Check if date1 is before date2
    static bool isDateBefore(const std::string &date1, const std::string &date2) {
        return date1 < date2; // Works because YYYY-MM-DD format is lexicographically comparable
    }

    // Check if date is in the future (compared to today)
    static bool isFutureDate(const std::string &date) {
        std::string today = getCurrentDateYYYYMMDD();
        return date > today;
    }
    
    // Check if date is in the past
    static bool isPastDate(const std::string &date) {
        std::string today = getCurrentDateYYYYMMDD();
        return date < today;
    }

    // Format date to display format (e.g., "Monday, 05 Jan 2026")
    static std::string formatDateForDisplay(const std::string &dateStr) {
        std::tm tm = {};
        std::istringstream ss(dateStr);
        char dash;
        int year, month, day;
        
        if (!(ss >> year >> dash >> month >> dash >> day)) {
            return dateStr; // Return original if parsing fails
        }

        tm.tm_year = year - 1900;
        tm.tm_mon = month - 1;
        tm.tm_mday = day;
        tm.tm_hour = 12;
        
        std::time_t tt = std::mktime(&tm);
        if (tt == -1) return dateStr;
        
        #ifdef _WIN32
            localtime_s(&tm, &tt);
        #else
            tm = *std::localtime(&tt);
        #endif
        
        char buf[50];
        std::strftime(buf, sizeof(buf), "%A, %d %b %Y", &tm);
        return std::string(buf);
    }
    
    // Validate date format YYYY-MM-DD
    static bool isValidDateFormat(const std::string &dateStr) {
        if (dateStr.length() != 10) return false;
        if (dateStr[4] != '-' || dateStr[7] != '-') return false;
        
        try {
            std::istringstream ss(dateStr);
            char dash;
            int year, month, day;
            
            if (!(ss >> year >> dash >> month >> dash >> day)) {
                return false;
            }
            
            // Basic validation
            if (year < 2000 || year > 2100) return false;
            if (month < 1 || month > 12) return false;
            if (day < 1 || day > 31) return false;
            
            // Check valid day for month
            int daysInMonth[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
            if (month == 2 && ((year % 4 == 0 && year % 100 != 0) || (year % 400 == 0))) {
                daysInMonth[1] = 29;
            }
            
            return day <= daysInMonth[month - 1];
            
        } catch (...) {
            return false;
        }
    }
};

} // namespace Railway

#endif