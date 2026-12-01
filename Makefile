# Compilateur OpenMPI pour C++
CXX = mpicxx
CXXFLAGS = -Wall -Wextra -std=c++11 -g

VALGRINDFLAGS = --leak-check=full --show-leak-kinds=all --track-origins=yes --log-file=valgrind.%p.log

TARGET = simulation
SRC = main.c++ monde.c++ simulation.c++ affichage.c++
OBJ = $(SRC:.c++=.o)
VALGRINDFILES = valgrind.*.log

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CXX) $(CXXFLAGS) -o $(TARGET) $(OBJ)

%.o: %.c++
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Utilisation : make run NP=5 ROOT=1 (ou make run par défaut 4 processus, root 0)
NP ?= 4
FICHIER=monde1.txt
ROOT ?= 0

run: $(TARGET)
	mpirun -np $(NP) ./$(TARGET) $(FICHIER) $(ROOT)

valgrind:
	mpirun -np $(NP) valgrind $(VALGRINDFLAGS) ./$(TARGET) $(FICHIER) $(ROOT)

clean:
	rm -f $(OBJ) $(TARGET) $(VALGRINDFILES)

rebuild: clean all

.PHONY: all run valgrind clean rebuild