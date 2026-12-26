#include "App.hpp"
#include <iostream>
#include <exception>

/**
 * Railway Reservation System
 * 
 * A comprehensive terminal-based railway booking system
 * Features:
 * - Train search by source/destination
 * - Real-time seat availability (Confirmed/RAC/Waiting List)
 * - Smart cancellation with refund policy
 * - Automatic waitlist promotion
 * - Data persistence with crash protection
 * 
 * @author Piyush Tiwary
 * @version 2.0
 * @date 2026-01-09
 */

int main() {
    try {
        // Display welcome banner
        std::cout << "\n";
        std::cout << "╔════════════════════════════════════════════════════════╗\n";
        std::cout << "║                                                        ║\n";
        std::cout << "║       🚂  RAILWAY RESERVATION SYSTEM  🚂               ║\n";
        std::cout << "║                                                        ║\n";
        std::cout << "║          Welcome to Indian Railways Booking            ║\n";
        std::cout << "║                  Version 2.0                           ║\n";
        std::cout << "║                                                        ║\n";
        std::cout << "╚════════════════════════════════════════════════════════╝\n";
        std::cout << "\n";
        std::cout << "📌 Loading system...\n";
        
        // Initialize and run application
        Railway::App app;
        
        std::cout << "✅ System ready!\n";
        Railway::Utils::pause();
        
        // Run main application loop
        app.run();
        
        return 0;
        
    } catch (const Railway::RailwayException& e) {
        // Handle custom exceptions
        std::cerr << "\n❌ RAILWAY SYSTEM ERROR:\n";
        std::cerr << "   " << e.what() << "\n";
        
        if (!e.getContext().empty()) {
            std::cerr << "   Context: " << e.getContext() << "\n";
        }
        
        std::cerr << "\nThe application will now exit.\n";
        std::cerr << "Please contact support if this problem persists.\n\n";
        
        return 1;
        
    } catch (const std::exception& e) {
        // Handle standard exceptions
        std::cerr << "\n❌ CRITICAL SYSTEM ERROR:\n";
        std::cerr << "   " << e.what() << "\n";
        std::cerr << "\nThe application encountered an unexpected error.\n";
        std::cerr << "Please restart the application.\n\n";
        
        return 1;
        
    } catch (...) {
        // Handle unknown exceptions
        std::cerr << "\n❌ UNKNOWN ERROR:\n";
        std::cerr << "   An unexpected error occurred.\n";
        std::cerr << "\nPlease restart the application.\n\n";
        
        return 2;
    }
}