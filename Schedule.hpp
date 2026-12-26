#ifndef SCHEDULE_HPP
#define SCHEDULE_HPP

#include <set>
#include <string>
#include <vector>
#include <sstream>
#include "Utils.hpp"

namespace Railway {

class Schedule {
    // Weekdays indices 0..6 (Sun..Sat)
    std::set<int> weekdays;
    
public:
    Schedule() = default;
    
    explicit Schedule(const std::vector<std::string> &days) {
        for (const auto &d : days) {
            if (d == "Sun") weekdays.insert(0);
            else if (d == "Mon") weekdays.insert(1);
            else if (d == "Tue") weekdays.insert(2);
            else if (d == "Wed") weekdays.insert(3);
            else if (d == "Thu") weekdays.insert(4);
            else if (d == "Fri") weekdays.insert(5);
            else if (d == "Sat") weekdays.insert(6);
            else if (d == "Daily") { 
                for (int i = 0; i < 7; ++i) weekdays.insert(i); 
            }
        }
    }

    // Check if train runs on given date
    bool runsOn(const std::string &date) const {
        try {
            int idx = Utils::weekdayIndexFromDate(date);
            return weekdays.count(idx) > 0;
        } catch (const DateException&) {
            return false; // Invalid date, train doesn't run
        }
    }

    // Serialize to comma-separated string - OPTIMIZED
    std::string serialize() const {
        if (weekdays.empty()) return "";
        
        std::ostringstream oss; // Use stringstream instead of string concatenation
        bool first = true;
        
        for (int i : weekdays) {
            if (!first) oss << ",";
            oss << Utils::weekdayName(i);
            first = false;
        }
        
        return oss.str();
    }

    // Deserialize from comma-separated string
    static Schedule deserialize(const std::string &csvDays) {
        std::vector<std::string> parts;
        std::string token;
        std::stringstream ss(csvDays);
        
        while (std::getline(ss, token, ',')) {
            parts.push_back(Utils::trim(token));
        }
        
        return Schedule(parts);
    }

    // Get list of weekday names
    std::vector<std::string> listWeekdays() const {
        std::vector<std::string> out;
        for (int i : weekdays) {
            out.push_back(Utils::weekdayName(i));
        }
        return out;
    }
    
    // Check if runs daily
    bool isDaily() const {
        return weekdays.size() == 7;
    }
    
    // Get user-friendly display string
    std::string toDisplayString() const {
        if (isDaily()) return "Daily";
        
        std::vector<std::string> days = listWeekdays();
        if (days.empty()) return "No Schedule";
        
        std::ostringstream oss;
        for (size_t i = 0; i < days.size(); ++i) {
            oss << days[i];
            if (i < days.size() - 1) oss << ", ";
        }
        
        return oss.str();
    }
    
    // Get number of days per week train runs
    int getDaysPerWeek() const {
        return static_cast<int>(weekdays.size());
    }
};

} // namespace Railway

#endif