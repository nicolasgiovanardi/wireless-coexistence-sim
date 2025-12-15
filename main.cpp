/**
 * Wireless Spectrum Coexistence Simulator (5G NR-U vs WiFi)
 * Author: Nicolas Giovanardi
 * Description: A discrete-event simulator to analyze inter-RAT coexistence 
 * in shared spectrum using Listen-Before-Talk (LBT).
 */

#include <iostream>
#include <vector>
#include <queue>
#include <random>
#include <iomanip>
#include <memory>
#include <cmath>

// ==========================================
// CONFIGURATION & CONSTANTS
// ==========================================
const double SIMULATION_TIME_MS = 1000.0; // 1 second simulation
const double CHANNEL_BANDWIDTH_MHZ = 20.0;

// LBT Parameters (Simplified for simulation)
const double SLOT_TIME_US = 9.0;
const double SIFS_US = 16.0;
const double DIFS_US = 34.0;
const int WIFI_CW_MIN = 15;
const int WIFI_CW_MAX = 1023;
const int NR_CW_MIN = 15; // 5G NR-U typically uses similar Cat 4 LBT
const int NR_CW_MAX = 63; // 5G might be more aggressive (smaller max window)

// Traffic Parameters
const double PACKET_SIZE_BYTES = 1500.0;
const double TX_RATE_MBPS = 54.0; 
const double TX_DURATION_US = (PACKET_SIZE_BYTES * 8.0) / TX_RATE_MBPS; // ~222 us

// ==========================================
// EVENT ENGINE
// ==========================================
enum EventType {
    PACKET_GENERATION,
    CHANNEL_SENSE,
    TX_START,
    TX_END
};

struct Event {
    double time;       // Global simulation time (us)
    EventType type;
    int nodeId;
    
    // Priority queue comparator (Min-Heap: lowest time first)
    bool operator>(const Event& other) const {
        return time > other.time;
    }
};

// Global Event Queue
std::priority_queue<Event, std::vector<Event>, std::greater<Event>> eventQueue;
double globalTime = 0.0;

// Random Number Generators
std::mt19937 rng(42);

// ==========================================
// CLASSES
// ==========================================

class Channel {
public:
    int activeTransmissions = 0;
    int totalCollisions = 0;

    bool isBusy() const {
        return activeTransmissions > 0;
    }

    void startTx() {
        activeTransmissions++;
    }

    void endTx() {
        if (activeTransmissions > 0) activeTransmissions--;
    }
    
    void recordCollision() {
        if (activeTransmissions > 1) {
            totalCollisions++;
        }
    }
};

class Node {
protected:
    int id;
    std::string type;
    int cwMin, cwMax;
    int currentCw;
    int backoffCounter;
    
    // Statistics
    int packetsGenerated = 0;
    int packetsSent = 0;
    int collisions = 0;

public:
    enum State { IDLE, BACKOFF, TRANSMITTING };
    State state = IDLE;

    Node(int nodeId, std::string nodeType, int cwMinVal, int cwMaxVal) 
        : id(nodeId), type(nodeType), cwMin(cwMinVal), cwMax(cwMaxVal) {
        currentCw = cwMin;
    }

    virtual ~Node() {}

    int getId() const { return id; }
    std::string getType() const { return type; }

    void scheduleNextPacket(double intervalMean) {
        std::exponential_distribution<double> dist(1.0 / intervalMean);
        double arrivalTime = globalTime + dist(rng);
        if (arrivalTime < SIMULATION_TIME_MS * 1000) {
            eventQueue.push({arrivalTime, PACKET_GENERATION, id});
        }
    }

    void generatePacket() {
        packetsGenerated++;
        if (state == IDLE) {
            startBackoff();
        }
        // If busy (transmitting or backing off), packet queues up (simplified: drop or queue)
    }

    void startBackoff() {
        state = BACKOFF;
        std::uniform_int_distribution<int> dist(0, currentCw);
        backoffCounter = dist(rng);
        
        // Schedule first sense check
        eventQueue.push({globalTime + DIFS_US, CHANNEL_SENSE, id});
    }

    void performLBT(Channel &channel) {
        if (channel.isBusy()) {
            // Channel busy: Pause backoff, check again later (wait 1 slot)
            eventQueue.push({globalTime + SLOT_TIME_US, CHANNEL_SENSE, id});
        } else {
            // Channel idle
            if (backoffCounter > 0) {
                backoffCounter--;
                eventQueue.push({globalTime + SLOT_TIME_US, CHANNEL_SENSE, id});
            } else {
                // Backoff finished: Transmit!
                transmit(channel);
            }
        }
    }

    void transmit(Channel &channel) {
        state = TRANSMITTING;
        channel.startTx();
        
        // Check for immediate collision
        channel.recordCollision();

        eventQueue.push({globalTime + TX_DURATION_US, TX_END, id});
    }

    void finishTx(Channel &channel) {
        channel.endTx();
        state = IDLE;
        packetsSent++;
        
        // Reset Contention Window after success (simplified)
        currentCw = cwMin;

        // In a full sim, we would check ACK here. 
        // If collision occurred, we would increase CW (Binary Exponential Backoff).
    }
    
    // Getters for Stats
    int getPacketsSent() const { return packetsSent; }
};

class WifiNode : public Node {
public:
    WifiNode(int id) : Node(id, "WiFi", WIFI_CW_MIN, WIFI_CW_MAX) {}
};

class NrNode : public Node {
public:
    // 5G NR-U is often more aggressive or has different slot alignments
    NrNode(int id) : Node(id, "5G-NR", NR_CW_MIN, NR_CW_MAX) {}
};

// ==========================================
// MAIN SIMULATION LOOP
// ==========================================

int main() {
    Channel channel;
    std::vector<std::unique_ptr<Node>> nodes;

    // --- SETUP: Create Nodes ---
    int numWifi = 5;
    int numNr = 5;
    
    std::cout << "--- Initializing Simulation ---" << std::endl;
    std::cout << "Scenario: " << numWifi << " WiFi Nodes vs " << numNr << " 5G NR-U Nodes" << std::endl;
    std::cout << "Simulation Time: " << SIMULATION_TIME_MS << " ms" << std::endl;

    for (int i = 0; i < numWifi; ++i) {
        nodes.push_back(std::make_unique<WifiNode>(i));
        nodes[i]->scheduleNextPacket(2000.0); // Mean inter-arrival 2ms (High Load)
    }
    for (int i = 0; i < numNr; ++i) {
        nodes.push_back(std::make_unique<NrNode>(numWifi + i));
        nodes[numWifi + i]->scheduleNextPacket(2000.0);
    }

    // --- RUN LOOP ---
    while (!eventQueue.empty()) {
        Event ev = eventQueue.top();
        eventQueue.pop();
        globalTime = ev.time;

        if (globalTime > SIMULATION_TIME_MS * 1000) break;

        Node* node = nodes[ev.nodeId].get();

        switch (ev.type) {
            case PACKET_GENERATION:
                node->generatePacket();
                node->scheduleNextPacket(2000.0); // Schedule next arrival
                break;
            
            case CHANNEL_SENSE:
                node->performLBT(channel);
                break;

            case TX_START: 
                // Handled inside performLBT -> transmit
                break;

            case TX_END:
                node->finishTx(channel);
                break;
        }
    }

    // --- RESULTS ---
    long totalWifiSent = 0;
    long totalNrSent = 0;

    std::cout << "\n--- Simulation Results ---" << std::endl;
    std::cout << std::left << std::setw(10) << "Node ID" 
              << std::setw(10) << "Type" 
              << std::setw(15) << "Packets Sent" << std::endl;
    std::cout << "-----------------------------------" << std::endl;

    for (const auto& node : nodes) {
        std::cout << std::setw(10) << node->getId() 
                  << std::setw(10) << node->getType() 
                  << std::setw(15) << node->getPacketsSent() << std::endl;

        if (node->getType() == "WiFi") totalWifiSent += node->getPacketsSent();
        else totalNrSent += node->getPacketsSent();
    }

    double wifiThroughput = (totalWifiSent * PACKET_SIZE_BYTES * 8) / (SIMULATION_TIME_MS * 1000) * 1000; // Mbps
    double nrThroughput = (totalNrSent * PACKET_SIZE_BYTES * 8) / (SIMULATION_TIME_MS * 1000) * 1000;

    std::cout << "\n--- Aggregate Performance ---" << std::endl;
    std::cout << "WiFi Total Throughput: " << wifiThroughput << " Mbps" << std::endl;
    std::cout << "5G NR Total Throughput: " << nrThroughput << " Mbps" << std::endl;
    std::cout << "Total Collisions Detected: " << channel.totalCollisions << std::endl;

    if (nrThroughput > wifiThroughput) {
        std::cout << "\n[Conclusion]: 5G NR-U achieved higher channel access probability." << std::endl;
    } else {
        std::cout << "\n[Conclusion]: WiFi maintained channel fairness." << std::endl;
    }

    return 0;
}