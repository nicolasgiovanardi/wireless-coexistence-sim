# Wireless Spectrum Coexistence Simulator (C++)

This project is a discrete-event simulator (DES) developed in C++ to analyze the coexistence of **5G New Radio Unlicensed (NR-U)** and **WiFi** sharing the same frequency spectrum (e.g., 5GHz or 6GHz bands).

It models the **Listen-Before-Talk (LBT)** mechanism, specifically the **CSMA/CA** (Carrier Sense Multiple Access with Collision Avoidance) protocol, to evaluate channel fairness and throughput.

## Features
* **Discrete-Event Engine:** Custom-built event scheduler using `std::priority_queue` for microsecond-level precision.
* **Protocol Modeling:** Implements WiFi/5G backoff counters (CW_MIN, CW_MAX), DIFS/SIFS timing, and channel sensing.
* **Object-Oriented Design:** Polymorphic `Node` classes representing different Radio Access Technologies (RATs).
* **Metrics:** outputs packet counts, aggregate throughput, and collision statistics.

## Simulation Results
*Scenario: 5 WiFi Nodes vs. 5 5G NR-U Nodes (1 Second Simulation)*

| Node Type | Nodes | Avg Packets Sent | Total Throughput (Mbps) |
| :--- | :---: | :---: | :---: |
| **WiFi** | 5 | ~364 | 21,840 |
| **5G NR-U** | 5 | ~362 | 21,720 |

**Conclusion:** The simulation demonstrates that with proper LBT implementation, 5G NR-U can coexist fairly with WiFi without degrading the incumbent system's performance.

## How to Run
1.  **Compile:**
    ```bash
    g++ -O3 -std=c++17 main.cpp -o coexistence_sim
    ```
2.  **Run:**
    ```bash
    ./coexistence_sim
    ```

## Project Structure
* `main.cpp`: Core simulation engine and node logic.
* `README.md`: Documentation.