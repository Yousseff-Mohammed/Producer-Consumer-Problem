# Producer/Consumer Commodity Price Monitor

## 📋 Overview
A bounded-buffer producer/consumer system implementing real-time commodity price monitoring using **System V IPC** (Shared Memory and Semaphores). This project demonstrates inter-process communication, synchronization primitives, and concurrent programming in C++.

## 🎯 Key Features

### ✨ Robust Architecture
- **Consumer-First Design**: Producers **must** wait for consumer to initialize the system
- **Process Validation**: Checks if consumer is alive before producers start
- **Thread-Safe Initialization**: Uses semaphore-protected initialization flag
- **Graceful Shutdown**: Signal handlers for clean resource cleanup

### 🔒 Synchronization Mechanisms
- **Mutual Exclusion**: Binary mutex semaphore protects critical sections
- **Buffer Management**: Counting semaphores for empty/full slots
- **Bounded Buffer**: Circular buffer with configurable size (1-100 entries)
- **Deadlock Prevention**: Proper semaphore ordering

### 📊 Real-Time Dashboard
- **Color-Coded Display**: Green (↑) for increase, Red (↓) for decrease, Cyan for no change
- **Price Tracking**: Current price with trend indicators
- **Rolling Average**: Average of last 5 price readings with trends
- **11 Commodities**: ALUMINIUM, COPPER, COTTON, CRUDEOIL, GOLD, LEAD, MENTHAOIL, NATURALGAS, NICKEL, SILVER, ZINC
- **Alphabetical Sorting**: Commodities displayed in order

### 🛡️ Error Handling
- **Buffer Size Validation**: Prevents overflow with max 100 entries
- **Size Mismatch Detection**: Interactive prompt if producer size > consumer size
- **Bounds Checking**: Validates buffer indices before access
- **Dead Consumer Detection**: Checks if consumer process is running
- **Positive Price Enforcement**: Regenerates negative prices

## 🏗️ Architecture

### Shared Memory Structure
```cpp
struct SharedBuffer {
    BufferItem items[MAX_BUFFER_SIZE];  // Circular buffer
    int in;                              // Producer write position
    int out;                             // Consumer read position
    int count;                           // Current items in buffer
    int size;                            // Buffer capacity
    int initialized;                     // Initialization flag
    pid_t consumer_pid;                  // Consumer process ID for validation
};
```

### Semaphores (System V IPC)
- **Semaphore 0**: Mutex (binary semaphore, initial = 1)
  - Protects critical section during buffer access
- **Semaphore 1**: Empty Slots (counting semaphore, initial = N)
  - Tracks available buffer space
  - Producers wait here when buffer is full
- **Semaphore 2**: Full Slots (counting semaphore, initial = 0)
  - Tracks filled buffer entries
  - Consumer waits here when buffer is empty

### Price Generation
- **Normal Distribution**: Prices follow Gaussian distribution N(μ, σ²)
- **Positive Values Only**: Negative prices are regenerated automatically
- **Configurable Parameters**: Mean, standard deviation, and update interval

## 🚀 Building the Project

### Prerequisites
```bash
# Install required packages
sudo apt-get update
sudo apt-get install build-essential g++

# Verify C++11 support
g++ --version
```

### Compilation
```bash
# Build both executables
make

# Output:
# - producer (executable)
# - consumer (executable)
```

### Clean Build
```bash
# Remove binaries only
make clean

# Remove IPC resources only
make clean-ipc

# Remove everything (binaries + IPC)
make cleanall
```

## 📖 Usage Guide

### Step 1: Start the Consumer (REQUIRED FIRST)

```bash
./consumer <buffer_size>

# Example: Create consumer with 40-slot buffer
./consumer 40
```

**Parameters:**
- `buffer_size`: Number of buffer entries (1-100)

**What it does:**
- Creates shared memory segment
- Initializes semaphores
- Sets up the dashboard
- Waits for producers to send data

### Step 2: Start Producers

```bash
./producer <commodity> <mean> <std_dev> <sleep_ms> <buffer_size>

# Examples:
./producer GOLD 1820.0 10.0 200 40 2> gold.log &
./producer SILVER 24.0 0.5 300 40 2> silver.log &
./producer CRUDEOIL 78.0 2.0 250 40 2> oil.log &
./producer NATURALGAS 7.1 0.5 180 40 2> gas.log &
./producer COPPER 8750.0 50.0 220 40 2> copper.log &
```

**Parameters:**
- `commodity`: Commodity name (max 10 chars)
  - Valid: ALUMINIUM, COPPER, COTTON, CRUDEOIL, GOLD, LEAD, MENTHAOIL, NATURALGAS, NICKEL, SILVER, ZINC
- `mean`: Average price (μ)
- `std_dev`: Price volatility (σ)
- `sleep_ms`: Milliseconds between updates
- `buffer_size`: Must be ≤ consumer's buffer size

**Producer Validation:**
1. ✅ Checks if consumer is running
2. ✅ Validates consumer process is alive
3. ✅ Verifies buffer size compatibility
4. ✅ Prompts user if size mismatch detected

### Quick Test Run
```bash
# Automated test with 3 producers
make test

# This will start:
# - Consumer with 40-slot buffer
# - GOLD producer (μ=1820, σ=10, 200ms interval)
# - SILVER producer (μ=24, σ=0.5, 300ms interval)
# - CRUDEOIL producer (μ=78, σ=2, 250ms interval)

# Logs saved to: gold.log, silver.log, oil.log
```

## 📊 Dashboard Interpretation

### Sample Display
```
+------------------+---------------+---------------+
| Currency         | Price         | AvgPrice      |
+------------------+---------------+---------------+
| ALUMINIUM        |    2450.35 ↑  |    2448.12 ↑  |
| COPPER           |    8750.20 ↓  |    8755.43 ↓  |
| COTTON           |      95.67 ↑  |      95.50 ↑  |
| CRUDEOIL         |      78.90 ↓  |      79.12 ↓  |
| GOLD             |    1825.50 ↑  |    1823.75 ↑  |
| LEAD             |       0.00    |       0.00    |
| MENTHAOIL        |       0.00    |       0.00    |
| NATURALGAS       |       7.15 ↑  |       7.12 ↑  |
| NICKEL           |       0.00    |       0.00    |
| SILVER           |      24.30 ↓  |      24.25 ↓  |
| ZINC             |       0.00    |       0.00    |
+------------------+---------------+---------------+
```

### Color Coding
- 🟢 **Green ↑**: Price/Average increased from previous value
- 🔴 **Red ↓**: Price/Average decreased from previous value
- 🔵 **Cyan (no arrow)**: No change or insufficient data

### Columns Explained
- **Currency**: Commodity name (alphabetically sorted)
- **Price**: Current price with trend vs. previous price
- **AvgPrice**: Rolling average of last 5 prices with trend

### Average Calculation Examples
| Prices Received | Average Calculation |
|----------------|---------------------|
| 1 price        | avg = price₁        |
| 2 prices       | avg = (p₁ + p₂) / 2 |
| 3 prices       | avg = (p₁ + p₂ + p₃) / 3 |
| 5 prices       | avg = (p₁ + p₂ + p₃ + p₄ + p₅) / 5 |
| 6+ prices      | avg = (last 5 prices) / 5 |

## 🔄 Process Flow

### Producer Workflow
```
1. Validate consumer is running
   ├─ Check shared memory exists
   ├─ Verify consumer PID is alive
   └─ Confirm initialization flag

2. Generate random price (normal distribution)
   └─ Regenerate if negative

3. Wait for empty buffer slot
   └─ sem_wait(empty) [blocks if buffer full]

4. Acquire mutex
   └─ sem_wait(mutex)

5. Write to buffer
   ├─ Store commodity name
   ├─ Store price
   ├─ Store timestamp
   └─ Update buffer->in pointer

6. Release mutex
   └─ sem_signal(mutex)

7. Signal full slot available
   └─ sem_signal(full)

8. Sleep for interval
   └─ usleep(sleep_ms * 1000)

9. Loop back to step 2
```

### Consumer Workflow
```
1. Initialize system
   ├─ Create shared memory
   ├─ Initialize semaphores
   ├─ Set consumer_pid
   └─ Set initialized flag

2. Display empty dashboard
   └─ Show all commodities with 0.00

3. Wait for full buffer slot
   └─ sem_wait(full) [blocks if buffer empty]

4. Acquire mutex
   └─ sem_wait(mutex)

5. Read from buffer
   ├─ Get commodity name
   ├─ Get price
   ├─ Get timestamp
   └─ Update buffer->out pointer

6. Release mutex
   └─ sem_signal(mutex)

7. Signal empty slot available
   └─ sem_signal(empty)

8. Update commodity data
   ├─ Add to price history (deque)
   ├─ Maintain last 5 prices
   ├─ Calculate new average
   └─ Determine arrow direction

9. Refresh dashboard
   └─ Display updated values

10. Loop back to step 3
```

## 🛠️ Advanced Features

### Consumer-First Enforcement
Producers cannot start without an active consumer:
```cpp
// Producer checks shared memory existence
sharedMemoryId = shmget(SHM_KEY, sizeof(SharedBuffer), 0666);
if (sharedMemoryId < 0) {
    cerr << "[ERROR] Shared Memory not found!" << endl;
    cerr << ">>> The Consumer MUST be running first." << endl;
    return 1;
}

// Producer verifies consumer process is alive
if (kill(buffer->consumer_pid, 0) == -1 && errno == ESRCH) {
    cerr << "[ERROR] Consumer process seems dead." << endl;
    return 1;
}
```

### Interactive Buffer Size Validation
If producer requests larger buffer than consumer:
```cpp
if (buffer_size > consumer_size) {
    cerr << "[ERROR] Requested size > Consumer's size" << endl;
    
    while (buffer_size > consumer_size) {
        cout << "Please enter a valid buffer size (<= " 
             << consumer_size << "): ";
        cin >> buffer_size;
    }
}
```

### Graceful Shutdown
Both processes handle termination signals:
```cpp
signal(SIGINT, cleanup);   // Ctrl+C
signal(SIGTERM, cleanup);  // kill command

void cleanup(int signum) {
    // Consumer marks system as uninitialized
    buffer->initialized = 0;
    buffer->consumer_pid = 0;
    
    // Detach from shared memory
    shmdt(buffer);
    exit(0);
}
```

## 🧪 Testing Scenarios

### Test 1: Normal Operation
```bash
# Terminal 1: Start consumer
./consumer 40

# Terminal 2: Start multiple producers
./producer GOLD 1820 10 200 40 &
./producer SILVER 24 0.5 300 40 &
./producer CRUDEOIL 78 2 250 40 &

# Expected: Dashboard updates smoothly with all commodities
```

### Test 2: Producer-Before-Consumer (Error Case)
```bash
# Try starting producer first
./producer GOLD 1820 10 200 40

# Expected Output:
# [ERROR] Shared Memory not found!
# >>> The Consumer MUST be running first.
```

### Test 3: Buffer Size Mismatch
```bash
# Terminal 1: Consumer with size 20
./consumer 20

# Terminal 2: Producer with size 50
./producer GOLD 1820 10 200 50

# Expected: Interactive prompt to enter valid size (≤ 20)
```

### Test 4: Stress Test (Small Buffer)
```bash
# Small buffer with many fast producers
./consumer 5 &

for i in {1..10}; do
    ./producer GOLD 1820 10 50 5 &
done

# Expected: Producers block when buffer fills, no crashes
```

### Test 5: Dead Consumer Detection
```bash
# Start system normally
./consumer 40 &
./producer GOLD 1820 10 200 40 &

# Kill consumer
pkill -f consumer

# Start new producer
./producer SILVER 24 0.5 300 40

# Expected: Error message about dead consumer
```

### Test 6: Single Price Data
```bash
# Start consumer
./consumer 20

# Start producer with very long interval
./producer GOLD 1820 0.1 10000 20

# Expected: 
# - Initial: 0.00 (cyan)
# - After 1st price: price shown, avg = price, no arrow
# - After 2nd price: arrow appears based on trend
```


---

## 📝 Log Files

Producer logs are written to stderr and can be redirected:

```bash
# Redirect to file
./producer GOLD 1820 10 200 40 2> gold.log

# View real-time logs
tail -f gold.log
```

**Sample Log Output:**
```
[11/22/2025 14:30:15.234] GOLD: Producer started (mean=1820, std_dev=10, sleep=200ms)
[11/22/2025 14:30:15.235] GOLD: generating a new value 1825.50
[11/22/2025 14:30:15.236] GOLD: trying to get mutex on shared buffer
[11/22/2025 14:30:15.237] GOLD: placing 1825.50 on shared buffer
[11/22/2025 14:30:15.238] GOLD: sleeping for 200 ms
```

## 🔍 Technical Details

### IPC Resources
- **Shared Memory Key**: `0x000004d2` (1234 decimal)
- **Semaphore Key**: `0x0000162e` (5678 decimal)
- **Shared Memory Size**: sizeof(SharedBuffer) ≈ 11KB

### Buffer Limits
- **Maximum Buffer Size**: 100 entries
- **Maximum Commodity Name**: 10 characters + null terminator
- **History Size**: Last 5 price readings per commodity

### Performance Considerations
- **Update Frequency**: Dashboard updates after every item consumed
- **Sleep Intervals**: Recommended 100-500ms for smooth operation
- **Concurrent Producers**: Tested with up to 20 simultaneous producers

## 📚 Implementation Highlights

### Race Condition Prevention
```cpp
// Atomic initialization check
sem_wait(semid, 0);  // Acquire mutex first
if (buffer->initialized == 0) {
    // Only one process initializes
    buffer->initialized = 1;
    // Initialize semaphores and buffer
}
sem_signal(semid, 0);
```

### Bounds Checking
```cpp
// Validate before access
if (buffer->out < 0 || buffer->out >= buffer->size) {
    buffer->out = 0;  // Reset to safe value
}
```

### Positive Price Guarantee
```cpp
// Regenerate until positive
double price;
do { 
    price = dist(gen); 
} while (price < 0);
```

## 🎓 Learning Outcomes

This project demonstrates:
- ✅ **Inter-Process Communication** via System V IPC
- ✅ **Synchronization** using semaphores (mutex, counting)
- ✅ **Bounded Buffer** implementation (circular buffer)
- ✅ **Producer-Consumer** pattern
- ✅ **Critical Section** management
- ✅ **Deadlock Prevention** through proper locking order
- ✅ **Signal Handling** for graceful shutdown
- ✅ **Process Validation** and lifecycle management
- ✅ **Error Handling** and recovery strategies
- ✅ **Random Number Generation** (normal distribution)

## 📄 Files Structure

```
project/
├── producer.cpp      # Producer process implementation
├── consumer.cpp      # Consumer process implementation
├── Makefile          # Build and management commands
├── README.md         # This file
└── *.log             # Producer log files (generated)
```


---

**Last Updated**: November 2025  
**Version**: 2.0  
**License**: Educational Use