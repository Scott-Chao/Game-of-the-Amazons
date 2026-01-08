# The Game of the Amazons - AI System

A high-performance implementation of **The Game of the Amazons** featuring a robust AI engine based on Monte Carlo Tree Search (MCTS) and Bitboard optimizations. This project was developed in C++ using the EasyX graphics library.

## 📖 Introduction

The Game of the Amazons is a territory-based abstract strategy game. This project implements a complete game loop with a graphical user interface (GUI) and a competitive AI capable of handling the game's high branching factor.

The system is built upon a **Model-View-Controller (MVC)** architecture:
* **Model:** Handles core logic, bitboard state maintenance, and rule validation.
* **View:** Renders the UI using EasyX.
* **Controller:** Coordinates user input and AI scheduling.

## ✨ Features

* **Game Modes:**
    * Player vs. Player (PvP)
    * Player vs. AI (AI plays White or Black)
* **Advanced AI Engine:**
    * **Algorithm:** MCTS (Monte Carlo Tree Search) with PUCT selection strategy.
    * **Heuristics:** A complex evaluation system considering Territory (Queen/King distance), Spatial Position, and Mobility.
* **Save & Load System:**
    * Binary serialization for board states with human-readable move history.
    * Support for renaming and deleting save files via UI.
* **Optimization:**
    * **Bitboards:** Uses 64-bit integers to represent the board, allowing O(1) logical operations and move validation.
    * **Memory Pooling:** Custom allocator for MCTS nodes to eliminate heap allocation overhead during search.

## 🧠 AI & Algorithms

The AI module addresses the complexity of Amazons through several key technologies:

1.  **Bitboard Representation:**
    * The board is compressed into 64-bit integers (`white_amazons`, `black_amazons`, `arrows`, `occupied`).
    * Pre-computed masks accelerate move generation by turning complex ray-casting into simple bitwise lookups.

2.  **Evaluation Function:**
    The AI evaluates game states using a weighted combination of factors:
    * **Territory Control:** Global and local influence based on distance metrics.
    * **Positioning:** Measures how "tight" or "free" the pieces are on the board.
    * **Mobility:** Calculates the available move options for each player.
    * **Endgame Logic:** Identification of sealed territories to secure the win.

## 🛠️ Build & Requirements

### Prerequisites
* **OS:** Windows (Required for `<windows.h>` and EasyX).
* **Compiler:** MSVC (Visual Studio 2019 or later recommended).
* **Library:** [EasyX Graphics Library](https://easyx.cn/) must be installed.

### Setup in Visual Studio
1.  Clone this repository.
2.  Open the `.sln` solution file.
3.  Ensure `EasyX` is correctly configured in your project properties.
4.  Build and Run in **Release** mode for optimal AI performance.

## 📂 File Structure

* `game_controller.cpp/h`: Main loop, input handling, and state management.
* `game_model.cpp/h`: Game rules, logic, and file I/O operations.
* `game_renderer.cpp/h`: Rendering logic using EasyX.
* `ai_engine.cpp/h`: MCTS implementation and evaluation algorithms.
* `bitboard.h`: Low-level bit manipulation helpers.

## 📜 License

This project is licensed under the **MIT License**. You are free to use, modify, and distribute the code as long as the original copyright notice is included.
