# Contributing

Thank you for your interest in contributing to the **Railway Reservation System**!

## Development Guidelines

1. **Fork & Branch**: Create a feature branch from `main` (e.g., `feat/unique-train-ids` or `fix/windows-utf8`).
2. **Code Style**:
   - Keep code compatible with **C++17**.
   - Place domain classes and helpers inside `namespace Railway`.
   - Prefer explicit `#include` headers inside each `.hpp` file so headers stay self-contained.
   - Use constants in `Constants.hpp` instead of hard-coding numeric thresholds or rates.
   - Use the custom exception hierarchy in `Exceptions.hpp` for error reporting.
3. **Build Check**: Verify compilation before opening a pull request:
   ```bash
   g++ -std=c++17 -O2 -Wall -Wextra main.cpp -o railway
   ```
4. **Data Hygiene**: Do not commit runtime-generated `data/` files, `.tmp`, `.backup*`, or compiled binaries.
5. **Pull Request**: Provide a concise summary of the change and how you tested it (booking, cancellation, persistence, and error paths).
