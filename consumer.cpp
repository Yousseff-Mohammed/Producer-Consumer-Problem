#include <iostream>
#include <vector>
#include <cstring>
#include <cstdlib>
#include <map>
#include <deque>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/sem.h>
#include <unistd.h>
#include <iomanip>
#include <signal.h>
#include <cmath>

using namespace std;

#define SHM_KEY 1234
#define SEM_KEY 5678
#define MAX_NAME_LENGTH 11
#define MAX_BUFFER_SIZE 100
#define HISTORY_SIZE 5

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

struct CommodityData {
    double current_price;
    double prev_price;
    deque<double> history;
    double prev_avg;
    bool has_data;
};

int sharedMemoryId_global = -1;
int semaphoreId_global = -1;
SharedBuffer *buffer_global = NULL;

void cleanup(int signum) {
    (void)signum; 
    printf("\033[%d;1H", 20); 
    cerr << "\nShutting down consumer gracefully..." << endl;
    
    if (semaphoreId_global >= 0) {
        semctl(semaphoreId_global, 0, IPC_RMID);
    }
    if (buffer_global) {
        shmdt(buffer_global);
    }
    if (sharedMemoryId_global >= 0) {
        shmctl(sharedMemoryId_global, IPC_RMID, NULL);
    }
    exit(0);
}

void semaphore_wait(int semid, int sem_num) {
    struct sembuf sb = {(unsigned short)sem_num, -1, 0};
    if (semop(semid, &sb, 1) == -1) {
        perror("semaphore_wait failed");
        exit(1);
    }
}

void semaphore_signal(int semid, int sem_num) {
    struct sembuf sb = {(unsigned short)sem_num, 1, 0};
    if (semop(semid, &sb, 1) == -1) {
        perror("semaphore_signal failed");
        exit(1);
    }
}

double calculate_average(const deque<double>& history) {
    if (history.empty()) return 0.0;
    double sum = 0.0;
    for (double val : history) {
        sum += val;
    }
    return sum / history.size();
}

void display_dashboard(map<string, CommodityData>& commodities) {
    printf("\033[H\033[J");
    
    const char* border = "+------------------+---------------+---------------+";
    
    printf("%s\n", border);
    printf("| %-16s | %-13s | %-13s |\n", "Currency", "Price", "AvgPrice");
    printf("%s\n", border);
    
    for (auto const& pair : commodities) {
        const string& name = pair.first;
        const CommodityData& data = pair.second;

        printf("| %-16s |", name.c_str());
        
        if (!data.has_data) {
            printf(" \033[36m%7.2lf %s    \033[0m |", 0.0, " ");
            printf(" \033[36m%7.2lf %s    \033[0m |\n", 0.0, " ");
        } else {
            double avg = calculate_average(data.history);
            
            const char* price_color = "\033[36m";
            const char* avg_color = "\033[36m";
            const char* price_arrow = " ";
            const char* avg_arrow = " ";
            
            if (data.prev_price > 0) {
                if (data.current_price > data.prev_price) {
                    price_color = "\033[32m"; 
                    price_arrow = "↑";
                } else if (data.current_price < data.prev_price) {
                    price_color = "\033[31m"; 
                    price_arrow = "↓";
                }
            }
            
            if (data.prev_avg > 0 && data.history.size() >= 2) {
                if (avg > data.prev_avg) {
                    avg_color = "\033[32m"; 
                    avg_arrow = "↑";
                } else if (avg < data.prev_avg) {
                    avg_color = "\033[31m"; 
                    avg_arrow = "↓";
                }
            }
            
            printf(" %s%7.2lf %s    \033[0m |", price_color, data.current_price, price_arrow);
            printf(" %s%7.2lf %s    \033[0m |\n", avg_color, avg, avg_arrow);
        }
    }
    
    printf("%s\n", border);
    fflush(stdout);
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        cerr << "Usage: " << argv[0] << " <buffer_size>" << endl;
        return 1;
    }

    int requested_buffer_size = atoi(argv[1]);

    if (requested_buffer_size <= 0 || requested_buffer_size > MAX_BUFFER_SIZE) {
        cerr << "Error: buffer_size must be between 1 and " << MAX_BUFFER_SIZE << endl;
        return 1;
    }

    signal(SIGINT, cleanup);
    signal(SIGTERM, cleanup);

    int shmid = shmget(SHM_KEY, sizeof(SharedBuffer), IPC_CREAT | 0666);
    if (shmid < 0) {
        perror("shmget");
        return 1;
    }
    sharedMemoryId_global = shmid;

    SharedBuffer *buffer = (SharedBuffer *)shmat(shmid, NULL, 0);
    if (buffer == (SharedBuffer *)(-1)) {
        perror("shmat");
        return 1;
    }
    buffer_global = buffer;

    int semid = semget(SEM_KEY, 3, IPC_CREAT | 0666);
    if (semid < 0) {
        perror("semget");
        return 1;
    }
    semaphoreId_global = semid;

    if (buffer->initialized == 0) {
         semaphoreUnion arg;
         arg.val = 1;
         semctl(semid, 0, SETVAL, arg);
         arg.val = requested_buffer_size;
         semctl(semid, 1, SETVAL, arg);
         arg.val = 0;
         semctl(semid, 2, SETVAL, arg);
         
         buffer->in = 0;
         buffer->out = 0;
         buffer->count = 0;
         buffer->size = requested_buffer_size;
         buffer->consumer_pid = getpid();
         buffer->initialized = 1;
    }

    map<string, CommodityData> commodities;
    string all_commodities[] = {"ALUMINIUM", "COPPER", "COTTON", "CRUDEOIL", 
                                "GOLD", "LEAD", "MENTHAOIL", "NATURALGAS", 
                                "NICKEL", "SILVER", "ZINC"};
                                
    for (const string& commodity : all_commodities) {
        commodities[commodity].current_price = 0.0;
        commodities[commodity].prev_price = 0.0;
        commodities[commodity].prev_avg = 0.0;
        commodities[commodity].has_data = false;
    }

    display_dashboard(commodities);

    int update_counter = 0;
    const int UPDATE_THRESHOLD = 1; 

    while (true) {
        semaphore_wait(semid, 2);
        semaphore_wait(semid, 0);

        if (buffer->out < 0 || buffer->out >= buffer->size) {
            buffer->out = 0;
        }

        BufferItem item = buffer->items[buffer->out];
        buffer->out = (buffer->out + 1) % buffer->size;
        buffer->count--;

        semaphore_signal(semid, 0);
        semaphore_signal(semid, 1);

        string commodity = item.commodity;
        
        if (commodities.find(commodity) != commodities.end()) {
            CommodityData& data = commodities[commodity];
            data.prev_price = data.current_price;
            data.prev_avg = calculate_average(data.history);
            data.current_price = item.price;
            data.has_data = true;
            data.history.push_back(item.price);
            if (data.history.size() > HISTORY_SIZE) {
                data.history.pop_front();
            }
            
            update_counter++;
            if (update_counter >= UPDATE_THRESHOLD) {
                display_dashboard(commodities);
                update_counter = 0;
            }
        }
    }

    return 0;
}