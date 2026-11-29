#include <mpi.h>
#include <cmath>
#include "monde.hpp"

void niveau1(struct monde *m)
{

    // Pour chaque île
    for (int i = 0; i < m->nb_iles; i++)
    {
        ile *ile = m->mes_iles[i];
        double somme_revenus = 0;
        double somme_diff_absolues = 0;

        for (int j = 0; j < m->mes_iles[i]->nb_hab; j++)
        {
            habitant *h = ile->liste_hab[j];

            // pré-calcul pour la mise à jour de l'indice de Gini
            somme_revenus += h->revenu; // ajout ri
            for (int k = 0; k < m->mes_iles[i]->nb_hab; k++)
            {
                habitant *h2 = ile->liste_hab[k];
                somme_diff_absolues += fabs(h->revenu - h2->revenu); // ajout |ri - rj|
            }

            // habitant prend un an
            h->age += 1;

            // idexation du salaires en fonction de l'inflation de l'île
            double inflation = ile->inflation; // en pourcentage
            h->revenu *= (1 + inflation / 100.0);

            // si un habitant a 18 ans, ont initialise son revenu
            if (h->age == 18)
            {
                h->revenu = 1000 + rand() % 9001;
            }
        }

        // Calcul de l'indice de Gini pour l'île (av maj salires)
        if (somme_revenus != 0)
        {
            ile->gini = somme_diff_absolues / (2 * ile->nb_hab * somme_revenus);
        }
        else
        {
            ile->gini = 0; // évite la division par zéro
        }

        // mortalité/naissance : au + 5% de la population meurt.
        // Il y a le même nombre de mort que de naissance.
        double taux_mortalite = (rand() / (double)RAND_MAX) * 0.05;
        int nb_morts = round(ile->nb_hab * taux_mortalite);
        // cout << "Taux de mortalité sur l'île " << ile->nom << " : " << taux_mortalite * 100 << "%" << "equivaut à " << ile->nb_hab * taux_mortalite << "morts"  << endl;

        // On choisit les indice aléatoirement
        int *indices_morts = (int *)malloc(nb_morts * sizeof(int));
        for (int i = 0; i < nb_morts; i++)
        {
            int indice;
            int deja_choisi = 1;
            do
            {
                indice = rand() % ile->nb_hab;

                // Vérifier que cet indice n'a pas déjà été choisi
                deja_choisi = 0;
                for (int j = 0; j < i; j++)
                {
                    if (indices_morts[j] == indice)
                    {
                        deja_choisi = 1;
                        break;
                    }
                }

            } while (deja_choisi);

            indices_morts[i] = indice;
        }

        // On met à jour les habitants morts et naissants
        for (int i = 0; i < nb_morts; i++)
        {
            update_habitant(ile, indices_morts[i]);
        }
        free(indices_morts);
    }
}

void niveau2(struct monde *m) {}

void niveau3(struct monde *m) {}

void simulation(monde *local_monde, int pid, int nb_proc, int nb_year)
{
    for (int i = 0; i < nb_year; i++)
    {
        // Tous les ans
        niveau1(local_monde);

        // Tous les 5 ans et on commence an 0
        if (i % 5 == 4)
        {
            MPI_Barrier(MPI_COMM_WORLD);
            niveau2(local_monde);
        }

        // Tous les 10 ans et on commence an 0
        if (i % 10 == 9)
        {
            MPI_Barrier(MPI_COMM_WORLD);
            niveau3(local_monde);
        }

        // cout << endl;
        // cout << "====================================" << endl;
        // cout << "       PROCESSUS " << pid << " itération: " << i << endl;
        // cout << "====================================" << endl;

        // show(pid, nb_proc, local_monde);
        // MPI_Barrier(MPI_COMM_WORLD);
    }
}