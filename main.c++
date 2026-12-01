#include <iostream>
#include <cstdlib>
#include <string>
#include <ctime>
#include <mpi.h>
#include "monde.hpp"
#include "simulation.hpp"

using namespace std;

int root = 0; // variable globale

int main(int argc, char *argv[])
{
    MPI_Init(&argc, &argv);
    int nb_proc, pid;
    MPI_Comm_size(MPI_COMM_WORLD, &nb_proc);
    MPI_Comm_rank(MPI_COMM_WORLD, &pid);

    // Initialisation du générateur de nombres aléatoires avec une graine différente pour chaque processus
    srand(time(NULL) + pid);

    if (argc >= 3)
    {
        root = stoi(argv[2]);
    }
    else
    {
        root = 0;
    }

    const char *filename;
    if (argc >= 2)
    {
        filename = argv[1];
    }
    else
    {
        filename = "monde2.txt";
    }

    struct monde *local_monde = generation(filename, nb_proc, pid, root);

    //show(pid, nb_proc, local_monde);

    MPI_Barrier(MPI_COMM_WORLD);

    simulation(local_monde, pid, nb_proc, 50);

    //show(pid, nb_proc, local_monde);
    MPI_Barrier(MPI_COMM_WORLD);

    liberer_monde(&local_monde);

    MPI_Finalize();
    return EXIT_SUCCESS;
}