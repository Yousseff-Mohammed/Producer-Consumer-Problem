#include <iostream>
#include <cstring>
#include <cstdlib>
#include <ctime>
#include <random>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/sem.h>
#include <unistd.h>
#include <iomanip>
#include <signal.h>
#include <limits>
#include <cerrno>
#include <algorithm>
#include <cctype>

using namespace std;

#define SHM_KEY 1234
#define SEM_KEY 5678
#define MAX_BUFFER_SIZE 100
#define MAX_NAME_LENGTH 11

struct BufferItem {
    char commodity[MAX_NAME_LENGTH];
    double price;
    time_t timestamp;
};

struct SharedBuffer {
    BufferItem items[MAX_BUFFER_SIZE];
    int in;
    int out;
    int count;
    int size;
    int initialized;
    pid_t consumer_pid;
};

union semaphoreUnion {
    int val;
    struct semid_ds *buf;
    unsigned short *array;
};

int sharedMemoryId_global = -1;
int semaphoreId_global = -1;
SharedBuffer *buffer_global = NULL;

const string VALID_COMMODITIES[] = {
    "ALUMINIUM", "COPPER", "COTTON", "CRUDEOIL", 
    "GOLD", "LEAD", "MENTHAOIL", "NATURALGAS", 
    "NICKEL", "SILVER", "ZINC"
};
const int NUM_COMMODITIES = 11;

void semaphore_wait(int semaphoreId, int sem_num) {
    struct sembuf sb = {(unsigned short)sem_num, -1, 0};
    if (semop(semaphoreId, &sb, 1) == -1) {
        perror("semaphore_wait failed");
        exit(1);
    }
}

void semaphore_signal(int semaphoreId, int sem_num) {
    struct sembuf sb = {(unsigned short)sem_num, 1, 0};
    if (semop(semaphoreId, &sb, 1) == -1) {
        perror("semaphore_signal failed");
        exit(1);
    }
}

void cleanup(int signum) {
    (void)signum;
    cerr << "\nShutting down producer gracefully..." << endl;
    if (buffer_global) {
        shmdt(buffer_global);
    }
    exit(0);
}

string get_timestamp() {
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    time_t now = ts.tv_sec;
    struct tm *tm_info = localtime(&now);
    char buffer[100];
    strftime(buffer, sizeof(buffer), "%m/%d/%Y %H:%M:%S", tm_info);
    char result[120];
    snprintf(result, sizeof(result), "[%s.%03ld]", buffer, ts.tv_nsec / 1000000);
    return string(result);
}

string to_upper(string str) {
    transform(str.begin(), str.end(), str.begin(), ::toupper);
    return str;
}

bool is_valid_commodity(const string& commodity) {
    string upper_commodity = to_upper(commodity);
    for (int i = 0; i < NUM_COMMODITIES; i++) {
        if (upper_commodity == VALID_COMMODITIES[i]) {
            return true;
        }
    }
    return false;
}

int main(int argc, char *argv[]) {
    if (argc != 6) {
        cerr << "Usage: " << argv[0] << " <commodity> <mean> <std_dev> <sleep_ms> <buffer_size>" << endl;
        return 1;
    }

    string commodity = argv[1];
    double mean = atof(argv[2]);
    double std_dev = atof(argv[3]);
    int sleep_ms = atoi(argv[4]);
    int requested_buffer_size = atoi(argv[5]);

    if (!is_valid_commodity(commodity)) {
        cerr << "Error: Invalid commodity '" << commodity << "'" << endl;
        cerr << "Valid commodities are: ";
        for (int i = 0; i < NUM_COMMODITIES; i++) {
            cerr << VALID_COMMODITIES[i];
            if (i < NUM_COMMODITIES - 1) cerr << ", ";
        }
        cerr << endl;
        return 1;
    }

    commodity = to_upper(commodity);

    if (requested_buffer_size <= 0 || requested_buffer_size > MAX_BUFFER_SIZE) {
        cerr << "Error: buffer_size must be between 1 and " << MAX_BUFFER_SIZE << endl;
        return 1;
    }

    if (commodity.length() >= MAX_NAME_LENGTH) {
        cerr << "Error: commodity name must be less than " << MAX_NAME_LENGTH << " characters" << endl;
        return 1;
    }

    signal(SIGINT, cleanup);
    signal(SIGTERM, cleanup);

    sharedMemoryId_global = shmget(SHM_KEY, sizeof(SharedBuffer), 0666);
    if (sharedMemoryId_global < 0) {
        cerr << "[ERROR] Shared Memory not found! (Error: " << strerror(errno) << ")" << endl;
        cerr << ">>> The Consumer MUST be running first." << endl;
        return 1;
    }

    buffer_global = (SharedBuffer *)shmat(sharedMemoryId_global, NULL, 0);
    if (buffer_global == (SharedBuffer *)(-1)) {
        perror("shmat");
        return 1;
    }
    SharedBuffer *buffer = buffer_global;

    semaphoreId_global = semget(SEM_KEY, 3, 0666);
    if (semaphoreId_global < 0) {
        cerr << "[ERROR] Semaphores not found! The Consumer must be running." << endl;
        shmdt(buffer);
        return 1;
    }
    int semaphoreId = semaphoreId_global;

    semaphore_wait(semaphoreId, 0);
    
    if (buffer->consumer_pid <= 0 || (kill(buffer->consumer_pid, 0) == -1 && errno == ESRCH)) {
        cerr << "[ERROR] Found Shared Memory, but the Consumer process (PID " 
             << buffer->consumer_pid << ") seems dead." << endl;
        cerr << ">>> Please run 'make clean-ipc' and restart the Consumer." << endl;
        
        semaphore_signal(semaphoreId, 0);
        shmdt(buffer);
        return 1;
    }

    if (buffer->initialized == 0) {
        cerr << "[ERROR] System exists but is not initialized!" << endl;
        semaphore_signal(semaphoreId, 0);
        shmdt(buffer);
        return 1;
    }

    int actual_buffer_size = buffer->size;
    
    if (requested_buffer_size != actual_buffer_size) {
        cerr << "[INFO] Requested buffer size: " << requested_buffer_size << endl;
        cerr << "[INFO] The only available buffer size is the consumer buffer size which is " 
             << actual_buffer_size << endl;
        cerr << "[INFO] Producer will use buffer size: " << actual_buffer_size << endl;
    }
    
    semaphore_signal(semaphoreId, 0);

    random_device rd;
    mt19937 gen(rd());
    normal_distribution<double> dist(mean, std_dev);

    cerr << get_timestamp() << " " << commodity << ": Producer started (mean=" 
         << mean << ", std_dev=" << std_dev << ", sleep=" << sleep_ms 
         << "ms, buffer_size=" << actual_buffer_size << ")" << endl;

    while (true) {
        double price;
        do { price = dist(gen); } while (price < 0);
        
        cerr << get_timestamp() << " " << commodity << ": generating a new value " 
             << fixed << setprecision(2) << price << endl;
        cerr << get_timestamp() << " " << commodity << ": trying to get mutex on shared buffer" << endl;
        
        semaphore_wait(semaphoreId, 1);
        semaphore_wait(semaphoreId, 0);

        if (buffer->in < 0 || buffer->in >= buffer->size) {
            cerr << "Error: buffer->in out of bounds, resetting to 0" << endl;
            buffer->in = 0;
        }

        strncpy(buffer->items[buffer->in].commodity, commodity.c_str(), MAX_NAME_LENGTH - 1);
        buffer->items[buffer->in].commodity[MAX_NAME_LENGTH - 1] = '\0';
        buffer->items[buffer->in].price = price;
        buffer->items[buffer->in].timestamp = time(NULL);
        
        cerr << get_timestamp() << " " << commodity << ": placing " 
             << fixed << setprecision(2) << price << " on shared buffer" << endl;
        
        buffer->in = (buffer->in + 1) % buffer->size;
        buffer->count++;

        semaphore_signal(semaphoreId, 0);
        semaphore_signal(semaphoreId, 2);

        cerr << get_timestamp() << " " << commodity << ": sleeping for " 
             << sleep_ms << " ms" << endl;
        usleep(sleep_ms * 1000);
    }

    shmdt(buffer);
    return 0;
}