#ifndef PASSENGER_HPP
#define PASSENGER_HPP

#include <string>
#include <utility>
#include <stdexcept>
#include "Types.hpp"
#include "Utils.hpp"
#include "Constants.hpp"
#include "Exceptions.hpp"

namespace Railway {

struct Passenger {
    std::string name;
    int age;
    SeatAllocation seat;  // Seat/Berth assignment

    // Default constructor
    Passenger() : age(0) {}
    
    // Constructor with validation
    Passenger(std::string n, int a) : name(std::move(n)), age(a) {
        validate();
    }
    
    // Constructor with seat allocation
    Passenger(std::string n, int a, SeatAllocation s) 
        : name(std::move(n)), age(a), seat(std::move(s)) {
        validate();
    }
    
    // Copy constructor
    Passenger(const Passenger& other) 
        : name(other.name), age(other.age), seat(other.seat) {}
    
    // Move constructor
    Passenger(Passenger&& other) noexcept
        : name(std::move(other.name)), age(other.age), seat(std::move(other.seat)) {}
    
    // Copy assignment
    Passenger& operator=(const Passenger& other) {
        if (this != &other) {
            name = other.name;
            age = other.age;
            seat = other.seat;
        }
        return *this;
    }
    
    // Move assignment
    Passenger& operator=(Passenger&& other) noexcept {
        if (this != &other) {
            name = std::move(other.name);
            age = other.age;
            seat = std::move(other.seat);
        }
        return *this;
    }
    
    // Validation
    bool isValid() const {
        return Utils::isValidPassengerName(name) && Utils::isValidAge(age);
    }
    
    void validate() const {
        if (name.empty()) {
            throw ValidationException("Passenger name cannot be empty", "name");
        }
        
        if (!Utils::isValidPassengerName(name)) {
            throw ValidationException(
                "Invalid passenger name. Use only letters, spaces, hyphens (2-" + 
                std::to_string(Config::MAX_PASSENGER_NAME_LENGTH) + " characters)", 
                "name"
            );
        }
        
        if (!Utils::isValidAge(age)) {
            throw ValidationException(
                "Age must be between " + std::to_string(Config::MIN_PASSENGER_AGE) + 
                " and " + std::to_string(Config::MAX_PASSENGER_AGE), 
                "age"
            );
        }
    }
    
    // Display passenger info
    std::string toString() const {
        return name + " (Age: " + std::to_string(age) + ")";
    }
    
    std::string toStringWithSeat() const {
        return name + " (Age: " + std::to_string(age) + ", Seat: " + seat.toString() + ")";
    }
};

} // namespace Railway

#endif