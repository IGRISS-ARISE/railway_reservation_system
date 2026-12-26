# Railway Reservation System (v2.0)

[![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus&logoColor=white)](https://isocpp.org/)
[![Platform](https://img.shields.io/badge/Platform-Windows%20%7C%20Linux%20%7C%20macOS-lightgrey)](#build--run)
[![Build](https://img.shields.io/badge/Build-g%2B%2B%20%7C%20CMake%20%7C%20Make-success)](#build--run)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)

A modular, terminal-based **Indian Railways Reservation System** written in modern C++17 with a clean header-only Object-Oriented architecture. It supports route searching, real-time multi-tier seat inventory (**Confirmed / RAC / Waiting List**), dynamic fare calculation, partial or full ticket cancellation with time-based refunds, automatic waitlist promotion, and crash-safe atomic file persistence.

---

## Table of Contents

- [Features](#features)
- [Architecture & OOP Design](#architecture--oop-design)
- [Project Structure](#project-structure)
- [Build & Run](#build--run)
- [Usage Guide](#usage-guide)
- [Pricing & Refund Policy](#pricing--refund-policy)
- [Configuration Constants](#configuration-constants)
- [Data Persistence & Safety](#data-persistence--safety)
- [Author & License](#author--license)

---

## Features

- **Route & Train Search**: Search across 140+ pre-loaded Indian Railways routes by source/destination city or state code (case-insensitive, partial matching), plus indexed `O(1)` lookup by train number.
- **Multi-Class & Multi-Tier Inventory**: Supports **General**, **Sleeper**, and **AC** classes with **Confirmed**, **RAC** (Reservation Against Cancellation), and **Waiting List** allocation across a 90-day rolling booking window (next 30 future dates displayed for booking).
- **Coach, Seat & Berth Allocation**: Automatically assigns coach prefixes (`GEN`, `S`, `A`), seat numbers (72 seats per coach), and berth types (`Lower`, `Middle`, `Upper`, `Side Lower`, `Side Upper` for Sleeper/AC; `Window`, `Aisle`, `Middle` for General) with collision detection.
- **Dynamic Fare Breakdown**: Computes distance-based fare, **5% GST**, class-specific reservation charges, and catering charges for premium trains (*Rajdhani* / *Shatabdi*).
- **Unique 10-Digit PNR Generation**: Generates collision-checked PNRs formatted as `[3-digit train suffix][6-digit timestamp][1 random digit]`, preloaded from persisted bookings on startup.
- **Smart Cancellation & Automatic Promotion**: Cancel by passenger name, passenger number, or entire booking; scales fares proportionally on partial cancellation; calculates time-based refunds; releases seats and promotes **RAC → CONFIRMED** and **WL → RAC**.
- **Custom Exception Hierarchy**: Structured exceptions (`RailwayException`, `ValidationException`, `InputException`, `FileException`, `NotFoundException`, `BookingException`, `DateException`) with contextual error messages.
- **Atomic File Persistence**: Writes updates via temporary `.tmp` files and atomic rename, while maintaining up to 3 rotating backups per data file.

---

## Architecture & OOP Design

```mermaid
flowchart TD
    Main["main.cpp (Entry Point & Exception Boundary)"] --> App["App (Workflow Controller)"]
    App --> Dir["TrainDirectory (Search & Indexing)"]
    App --> SeatMgr["SeatManager (Transaction Layer)"]
    App --> Store["Storage (Atomic Persistence & Backups)"]
    App --> PNR["PNRGenerator (Unique PNR Service)"]
    App --> List["LinkedList&lt;Booking&gt; (Custom Template)"]
    SeatMgr --> Dir
    Dir --> Train["Train (Inventory, Allocation & Fares)"]
    Train --> Sched["Schedule (Weekday Rules)"]
    List --> Book["Booking (Receipt, Refund & Serialization)"]
    Book --> Pax["Passenger (Validated Entity)"]
    Book --> Types["Types (Enums, SeatAllocation, FareBreakdown)"]
    Train --> Types
    Store --> Cfg["Constants / Utils / Exceptions"]
```

| OOP / Design Concept | Where It Is Applied |
| :--- | :--- |
| **Encapsulation** | Private state with validated public APIs across `Train`, `Booking`, `Passenger`, `Schedule`, `TrainDirectory`, and `PNRGenerator`. |
| **Inheritance & Polymorphism** | `RailwayException` extends `std::exception` and is specialized by 6 domain exception classes overriding `what()`. |
| **Generic Programming (Templates)** | Custom `LinkedList<T>` supporting move semantics (copy disabled), custom `Iterator`, and predicate-based `findIf`, `removeFirstIf`, `removeAllIf`, `updateIf`, and `count`. |
| **Separation of Concerns** | Distinct layers for UI workflows (`App`), directory indexing (`TrainDirectory`), inventory transactions (`SeatManager`), persistence (`Storage`), domain models (`Train`, `Booking`, `Passenger`, `Schedule`), and configuration (`Constants`). |
| **Resource Safety & Move Semantics** | `LinkedList<T>` implements RAII cleanup (`~LinkedList`) and move constructor/assignment while deleting copy operations to prevent shallow-copy double frees. |
| **Defensive Validation** | Strict input parsing in `Utils`, delimiter sanitization for pipe-delimited storage, and invariant validation inside `Passenger`, `Booking`, and `FareBreakdown`. |

---

## Project Structure

```text
.
├── main.cpp              # Entry point, welcome banner, and top-level exception handling
├── App.hpp               # Interactive CLI menu and booking/cancellation workflows
├── Booking.hpp           # Booking entity, receipt rendering, refund policy, serialization
├── Constants.hpp         # Centralized business rules, rates, limits, and file paths
├── Exceptions.hpp        # Custom exception hierarchy inheriting from std::exception
├── LinkedList.hpp        # Custom singly-linked list template with iterator & move semantics
├── Passenger.hpp         # Validated passenger model with Rule of Five & seat allocation
├── PNRGenerator.hpp      # 10-digit unique PNR generator backed by unordered_set
├── Schedule.hpp          # Weekday operating schedule matching & serialization
├── SeatManager.hpp       # Transaction wrapper for seat reservation, release & promotion
├── Storage.hpp           # Atomic file I/O, rotating backups, and initial train seeding
├── Train.hpp             # Train model, multi-tier seat inventory, berth & fare calculation
├── TrainDirectory.hpp    # Train collection indexed by number, source, and destination
├── Types.hpp             # SeatClass/BookingStatus enums, SeatAllocation, FareBreakdown, SeatInfo
├── Utils.hpp             # Input validation, string utilities, and date arithmetic helpers
├── CMakeLists.txt        # CMake build configuration (C++17)
├── Makefile              # Make build configuration (C++17)
├── CONTRIBUTING.md       # Contribution guidelines
├── LICENSE               # MIT License
└── .gitignore            # Git ignore rules (builds, IDE files, runtime data/)
```

> At runtime, the application automatically creates a `data/` directory containing `trains.txt`, `availability.txt`, `bookings.txt`, and rotating `.backup1`–`.backup3` files.

---

## Build & Run

### Prerequisites

- A C++17-compatible compiler (`g++` / MinGW-w64, `clang++`, or MSVC)
- Optional: `cmake` (>= 3.16) or `make`

### Option 1: Direct `g++`

```bash
g++ -std=c++17 -O2 -Wall -Wextra main.cpp -o railway
```

Run on Linux/macOS:

```bash
./railway
```

Run on Windows (enable UTF-8 for box-drawing characters, emojis, and `₹`):

```powershell
chcp 65001
.\railway.exe
```

### Option 2: CMake

```bash
cmake -S . -B build
cmake --build build --config Release
```

### Option 3: Make

```bash
make
make run
```

---

## Usage Guide

After launching the application, use the main menu:

1. **Book Trains** — Enter source and destination (city or state code), pick a date and seat class (`General`, `Sleeper`, or `AC`), enter passenger count (`1–6`), choose a train, confirm fare/status, and enter validated passenger details to receive a receipt and 10-digit PNR.
2. **Cancel Booking** — Look up an active booking by PNR, review the applicable refund policy, cancel by **passenger name**, **passenger number**, or **all passengers**, and trigger seat release plus automatic waitlist promotion.
3. **Check Reservation** — Enter a PNR to display the booking receipt, passenger seat assignments, fare breakdown, and full train details.
4. **Exit** — Atomically saves bookings, train definitions, and seat availability to `data/` before quitting.

---

## Pricing & Refund Policy

### Fare Calculation (`Constants.hpp` & `Train.hpp`)

| Class | Base Rate / km | Reservation Charge / Passenger | RAC / WL Quota | Catering Charge |
| :--- | :---: | :---: | :---: | :---: |
| **General** | ₹0.45 | ₹0.00 | None (Confirmed only) | ₹0.00 |
| **Sleeper** | ₹1.20 | ₹15.00 | 10% RAC / 20% WL | ₹50.00 (Rajdhani/Shatabdi only) |
| **AC** | ₹2.50 | ₹40.00 | 10% RAC / 20% WL | ₹50.00 (Rajdhani/Shatabdi only) |

> **GST**: `5%` applied to the base fare.

### Cancellation Refund Policy (`Booking.hpp`)

| Time Before Departure | Refund Policy |
| :--- | :--- |
| **>= 2 days (48+ hours)** | `100%` of total fare minus `₹50.00` cancellation fee |
| **1 day (24–48 hours)** | `50%` of total fare |
| **0 days (< 24 hours)** | `25%` of total fare |
| **Past departure date** | `0%` (No refund) |

---

## Configuration Constants

Key settings centralized in `Constants.hpp`:

| Constant | Value | Purpose |
| :--- | :---: | :--- |
| `MAX_TICKETS_PER_BOOKING` | `6` | Maximum passengers per PNR |
| `BOOKING_DAYS_AHEAD` | `90` | Days initialized in seat availability |
| `DISPLAY_DAYS_AHEAD` | `30` | Upcoming dates shown in the booking menu |
| `SEATS_PER_COACH` | `72` | Seat capacity per coach |
| `GEN_SEATS_DEFAULT` | `100` | Default General seats per train/date |
| `SLEEPER_SEATS_DEFAULT` | `200` | Default Sleeper seats per train/date |
| `AC_SEATS_DEFAULT` | `50` | Default AC seats per train/date |
| `PNR_LENGTH` | `10` | Exact PNR digit length |

---

## Data Persistence & Safety

- **Pipe-delimited flat files** under `data/` (`trains.txt`, `availability.txt`, `bookings.txt`) with comment headers and timestamps.
- **Crash-safe atomic writes**: Every save writes to `<filename>.tmp`, rotates up to 3 backups (`.backup1` → `.backup2` → `.backup3`), and atomically renames the temp file into place.
- **Graceful recovery**: Corrupt lines in data files are skipped with warnings instead of crashing startup.
- **Availability replay**: Baseline capacity is initialized first, and reserved deltas from `availability.txt` are replayed on top to restore prior session state.

---

## Author & License

- **Author**: Piyush Tiwary
 **License**: Released under the [MIT License](LICENSE).