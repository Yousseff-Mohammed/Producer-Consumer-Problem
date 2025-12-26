CXX = g++
CXXFLAGS = -Wall -Wextra -std=c++11 -pthread
LDFLAGS = -lrt

PRODUCER = producer
CONSUMER = consumer

PRODUCER_SRC = producer.cpp
CONSUMER_SRC = consumer.cpp

all: $(PRODUCER) $(CONSUMER)

$(PRODUCER): $(PRODUCER_SRC)
	$(CXX) $(CXXFLAGS) -o $(PRODUCER) $(PRODUCER_SRC) $(LDFLAGS)

$(CONSUMER): $(CONSUMER_SRC)
	$(CXX) $(CXXFLAGS) -o $(CONSUMER) $(CONSUMER_SRC) $(LDFLAGS)

clean:
	rm -f $(PRODUCER) $(CONSUMER) *.o
	ipcrm -M 1234; ipcrm -S 5678
	rm -f *.log

clean-ipc:
	@echo "Cleaning IPC resources..."
	@-ipcs -m | grep $(USER) | grep 0x000004d2 | awk '{print $$2}' | xargs -r ipcrm -m 2>/dev/null || true
	@-ipcs -s | grep $(USER) | grep 0x0000162e | awk '{print $$2}' | xargs -r ipcrm -s 2>/dev/null || true
	@echo "IPC resources cleaned (if any existed)"

cleanall: clean clean-ipc

test: all
	@echo "Starting consumer in background..."
	./$(CONSUMER) 40 &
	@sleep 1
	@echo "Starting GOLD producer..."
	./$(PRODUCER) GOLD 1820.0 10.0 200 40 2> gold.log &
	@sleep 0.5
	@echo "Starting SILVER producer..."
	./$(PRODUCER) SILVER 24.0 0.5 300 40 2> silver.log &
	@sleep 0.5
	@echo "Starting CRUDEOIL producer..."
	./$(PRODUCER) CRUDEOIL 78.0 2.0 250 40 2> oil.log &
	@echo ""
	@echo "Test running. Press Ctrl+C to stop all processes."
	@echo "Logs are being written to gold.log, silver.log, oil.log"

kill:
	@echo "Killing all producer and consumer processes..."
	@-pkill -f "./$(PRODUCER)" 2>/dev/null || true
	@-pkill -f "./$(CONSUMER)" 2>/dev/null || true
	@echo "All processes killed"

help:
	@echo "Available targets:"
	@echo "  make           - Build producer and consumer"
	@echo "  make clean     - Remove binaries"
	@echo "  make clean-ipc - Remove shared memory and semaphores"
	@echo "  make cleanall  - Remove binaries and IPC resources"
	@echo "  make test      - Run a test with sample producers"
	@echo "  make kill      - Kill all running producers/consumers"
	@echo "  make help      - Show this help message"
	@echo ""
	@echo "Usage examples:"
	@echo "  ./producer GOLD 1820 10 200 40"
	@echo "  ./consumer 40"

.PHONY: all clean clean-ipc cleanall test kill help