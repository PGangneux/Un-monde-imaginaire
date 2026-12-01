#include <iostream>
#include <cstdlib>
#include <string>
#include <ctime>
#include <mpi.h>
#include "monde.hpp"
#include "simulation.hpp"

using namespace std;

int main(int argc, char *argv[])
{
    MPI_Init(&argc, &argv);
    int nb_proc, pid, root;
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

    int nb_year = 100;

    struct monde *local_monde = generation(filename, nb_proc, pid, root);

    int global_nb_iles;

    MPI_Allreduce(&local_monde->nb_iles, &global_nb_iles, 1, MPI_INT, MPI_SUM, MPI_COMM_WORLD);

    show(pid, nb_proc, local_monde, global_nb_iles);

    MPI_Barrier(MPI_COMM_WORLD);

    simulation(local_monde, pid, nb_proc, nb_year, global_nb_iles);

    show(pid, nb_proc, local_monde, global_nb_iles);
    MPI_Barrier(MPI_COMM_WORLD);

    liberer_monde(&local_monde);

    MPI_Finalize();
    return EXIT_SUCCESS;
}