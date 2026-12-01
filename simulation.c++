#include <mpi.h>
#include <cmath>
#include "monde.hpp"
#include "simulation.hpp"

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

// Restitue le pid du processus sur lequel se trouve l'île
int getIlePID(int nb_proc, int numIle, int global_nb_iles)
{
    int quotient = global_nb_iles / nb_proc;
    int reste = global_nb_iles % nb_proc;
    int pid;
    // Si l'île se trouve sur un processus qui a une partie du reste
    if (numIle < (quotient + 1) * reste)
        pid = numIle / (quotient + 1);
    else
        // on enlève le nombre d'îles qui sont sur les processus qui ont une partie du reste du numéro de l'île recherché
        // et on divise par le nombre d'îles par processus puis on ajoute le nombre de processus qui ont une partie du reste (reste)
        pid = (numIle - (quotient + 1) * reste) / quotient + reste;
    return pid;
}

void compare_update_iles_seq(monde *m, ile *ile, int ile_voisine_num)
{
    // Évite la double mise à jour
    if (ile->num > ile_voisine_num)
    {
        int local_voisine_num = ile_voisine_num - m->mes_iles[0]->num;
        if (ile->gini > m->mes_iles[local_voisine_num]->gini)
            increase_revenu(ile);
        else
            increase_revenu(m->mes_iles[local_voisine_num]);
    }
}

void compare_update_iles_para(ile *ile, int pid_ile_voisine, int pid)
{
    float gini_voisine;
    MPI_Sendrecv(&ile->gini, 1, MPI_FLOAT, pid_ile_voisine, 0, &gini_voisine, 1, MPI_FLOAT, pid_ile_voisine, 0, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
    if (ile->gini < gini_voisine)
        increase_revenu(ile);
}

int lancerDe(int nb_lance)
{
    int meilleur_lance = 0;
    for (int i = 0; i < nb_lance; i++)
        meilleur_lance = max(meilleur_lance, 1 + rand() % 6);
    return meilleur_lance;
}

bool verifier_casser_pont(float mediane, float mediane_voisine)
{
    float diff_medianes = fabs(mediane - mediane_voisine);
    float ratio_diff = diff_medianes / ((mediane + mediane_voisine) / 2.0);
    return ratio_diff > 0.05;
}

void casser_ponts_iles_seq(ile *ile, int ile_voisine_num, monde *m, int local_ile_num, int global_nb_iles)
{
    // On évite les doublons et permet de ne pas casser le pont avant la comparaison du coefficient de Gini de chaque île
    if (ile->num > ile_voisine_num)
    {
        int local_voisine_num = ile_voisine_num - m->mes_iles[0]->num;
        float mediane = revenu_mediant_ile(ile);
        float mediane_voisine = revenu_mediant_ile(m->mes_iles[local_voisine_num]);
        if (verifier_casser_pont(mediane, mediane_voisine))
        {
            bool do_casser_pont;
            bool isIleSuperior = mediane > mediane_voisine;
            if (isIleSuperior)
                do_casser_pont = lancerDe(4) > lancerDe(2);
            else
                do_casser_pont = lancerDe(4) < lancerDe(2);

            if (do_casser_pont)
            {
                casser_pont(m, local_ile_num, ile_voisine_num, global_nb_iles);
                casser_pont(m, local_voisine_num, ile->num, global_nb_iles);
            }
        }
    }
}

void casser_ponts_iles_para(ile *ile, int pid_ile_voisine, monde *m, int local_ile_num, int ile_voisine_num, int global_nb_iles, int pid)
{
    float mediane = revenu_mediant_ile(ile);
    float mediane_voisine;

    MPI_Sendrecv(&mediane, 1, MPI_FLOAT, pid_ile_voisine, 1, &mediane_voisine, 1, MPI_FLOAT, pid_ile_voisine, 1, MPI_COMM_WORLD, MPI_STATUS_IGNORE);

    if (verifier_casser_pont(mediane, mediane_voisine))
    {
        int result;
        int result_voisine;
        bool do_casser_pont;
        bool isIleSuperior = mediane > mediane_voisine;
        if (isIleSuperior)
        {
            result = lancerDe(4);
            MPI_Send(&result, 1, MPI_INT, pid_ile_voisine, 2, MPI_COMM_WORLD);
            MPI_Recv(&result_voisine, 1, MPI_INT, pid_ile_voisine, 2, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
            do_casser_pont = result > result_voisine;
        }
        else
        {
            result = lancerDe(2);
            MPI_Recv(&result_voisine, 1, MPI_INT, pid_ile_voisine, 2, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
            MPI_Send(&result, 1, MPI_INT, pid_ile_voisine, 2, MPI_COMM_WORLD);
            do_casser_pont = result_voisine > result;
        }

        if (do_casser_pont)
            casser_pont(m, local_ile_num, ile_voisine_num, global_nb_iles);
    }
}

void compare_update_iles(monde *m, ile *ile, int ile_voisine_num, int pid_ile_voisine, int pid)
{
    if (pid_ile_voisine == pid)
        // Si l'île voisine se trouve sur le même procesus,
        // on fait une comparaison et une mise à jour en séquentiel
        compare_update_iles_seq(m, ile, ile_voisine_num);
    else
        compare_update_iles_para(ile, pid_ile_voisine, pid);
}

void casser_ponts_iles(monde *m, int year, ile *ile, int ile_voisine_num, int pid_ile_voisine, int local_ile_num, int global_nb_iles, int pid)
{
    // Tous les 5 ans et on commence an 0
    if (year % 5 == 4)
    {
        if (pid_ile_voisine == pid)
            casser_ponts_iles_seq(ile, ile_voisine_num, m, local_ile_num, global_nb_iles);
        else
            casser_ponts_iles_para(ile, pid_ile_voisine, m, local_ile_num, ile_voisine_num, global_nb_iles, pid);
    }
}

void niveau2(struct monde *m, int year, int nb_proc, int pid, int global_nb_iles)
{
    for (int local_ile_num = 0; local_ile_num < m->nb_iles; local_ile_num++)
    {
        struct ile *ile = m->mes_iles[local_ile_num];
        int nb_ponts = nb_ponts_ile(m, local_ile_num, global_nb_iles);
        int *indices_ponts = (int *)malloc(nb_ponts * sizeof(int));
        iles_voisines(indices_ponts, m, local_ile_num, global_nb_iles);

        for (int j = 0; j < nb_ponts; j++)
        {
            int ile_voisine_num = indices_ponts[j];

            int pid_ile_voisine = getIlePID(nb_proc, ile_voisine_num, global_nb_iles);

            compare_update_iles(m, ile, ile_voisine_num, pid_ile_voisine, pid);

            casser_ponts_iles(m, year, ile, ile_voisine_num, pid_ile_voisine, local_ile_num, global_nb_iles, pid);
        }
        free(indices_ponts);
    }
}

void niveau3(struct monde *m, int year)
{

    // Tous les 10 ans et on commence an 0
    if (year % 10 == 9)
    {
        MPI_Barrier(MPI_COMM_WORLD);
    }
}

void simulation(monde *local_monde, int pid, int nb_proc, int nb_year, int global_nb_iles)
{
    for (int year = 0; year < nb_year; year++)
    {
        niveau1(local_monde);
        niveau2(local_monde, year, nb_proc, pid, global_nb_iles);
        niveau3(local_monde, year);

        // cout << endl;
        // cout << "====================================" << endl;
        // cout << "       PROCESSUS " << pid << " itération: " << i << endl;
        // cout << "====================================" << endl;

        // show(pid, nb_proc, local_monde);
        // MPI_Barrier(MPI_COMM_WORLD);
    }
}