#ifndef EXCEPTIONS_HPP
#define EXCEPTIONS_HPP

#include <exception>
#include <string>
#include <sstream>

namespace Railway {

// ============================================
// BASE EXCEPTION CLASS
// ============================================
class RailwayException : public std::exception {
protected:
    std::string msg;
    std::string context;
    
public:
    explicit RailwayException(const std::string &m) : msg(m), context("") {}
    
    RailwayException(const std::string &m, const std::string &ctx) 
        : msg(m), context(ctx) {}
    
    const char* what() const noexcept override { 
        return msg.c_str(); 
    }
    
    std::string getFullMessage() const {
        if (context.empty()) return msg;
        return msg + " [Context: " + context + "]";
    }
    
    const std::string& getContext() const { return context; }
};

// ============================================
// INPUT VALIDATION EXCEPTION
// ============================================
class ValidationException : public RailwayException {
public:
    explicit ValidationException(const std::string &m) : RailwayException(m) {}
    
    ValidationException(const std::string &m, const std::string &field) 
        : RailwayException(m, "Field: " + field) {}
};

// ============================================
// INPUT STREAM EXCEPTION
// ============================================
class InputException : public RailwayException {
public:
    explicit InputException(const std::string &m) : RailwayException(m) {}
};

// ============================================
// FILE OPERATION EXCEPTION
// ============================================
class FileException : public RailwayException {
public:
    explicit FileException(const std::string &m) : RailwayException(m) {}
    
    FileException(const std::string &m, const std::string &filename) 
        : RailwayException(m, "File: " + filename) {}
};

// ============================================
// NOT FOUND EXCEPTION
// ============================================
class NotFoundException : public RailwayException {
public:
    explicit NotFoundException(const std::string &m) : RailwayException(m) {}
    
    // Specialized constructors for different entities
    static NotFoundException forPNR(const std::string &pnr) {
        return NotFoundException("Booking not found", "PNR: " + pnr);
    }
    
    static NotFoundException forTrain(int trainNumber) {
        return NotFoundException("Train not found", 
            "Train Number: " + std::to_string(trainNumber));
    }
    
    static NotFoundException forRoute(const std::string &src, const std::string &dst) {
        return NotFoundException("No trains found for route", 
            "From: " + src + " To: " + dst);
    }
    
private:
    NotFoundException(const std::string &m, const std::string &ctx) 
        : RailwayException(m, ctx) {}
};

// ============================================
// BOOKING OPERATION EXCEPTION
// ============================================
class BookingException : public RailwayException {
public:
    explicit BookingException(const std::string &m) : RailwayException(m) {}
    
    BookingException(const std::string &m, const std::string &pnr) 
        : RailwayException(m, "PNR: " + pnr) {}
    
    // Specialized factory methods
    static BookingException seatUnavailable(int trainNum, const std::string &date) {
        std::ostringstream oss;
        oss << "Train #" << trainNum << " on " << date;
        return BookingException("No seats available", oss.str());
    }
    
    static BookingException invalidCancellation(const std::string &pnr, const std::string &reason) {
        return BookingException("Cannot cancel: " + reason, pnr);
    }
};

// ============================================
// DATE OPERATION EXCEPTION
// ============================================
class DateException : public RailwayException {
public:
    explicit DateException(const std::string &m) : RailwayException(m) {}
    
    DateException(const std::string &m, const std::string &dateStr) 
        : RailwayException(m, "Date: " + dateStr) {}
    
    // Factory methods for common date errors
    static DateException invalidFormat(const std::string &dateStr) {
        return DateException("Invalid date format (expected YYYY-MM-DD)", dateStr);
    }
    
    static DateException pastDate(const std::string &dateStr) {
        return DateException("Date is in the past", dateStr);
    }
    
    static DateException tooFarInFuture(const std::string &dateStr) {
        return DateException("Date is too far in the future", dateStr);
    }
};

} // namespace Railway

#endif