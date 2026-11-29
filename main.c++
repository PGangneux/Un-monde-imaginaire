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

    // TODO à définir seulement dans le processus root
    // Ce ne serait pas mieux de juste récupérer les informations et tout de suite créer les mondes locaux
    // sans passer par un monde global ?
    // struct monde *mm = generation(filename, pid, root);

    // struct monde *local_monde = init_local_world(mm, nb_proc, pid);

    struct monde *local_monde = generation_para(filename, nb_proc, pid, root);

    // show(pid, nb_proc, local_monde);

    // MPI_Barrier(MPI_COMM_WORLD);

    // simulation(local_monde, pid, nb_proc, 5);

    // show(pid, nb_proc, local_monde);
    // MPI_Barrier(MPI_COMM_WORLD);

    // liberer_monde(&local_monde);

    MPI_Finalize();
    return EXIT_SUCCESS;
}