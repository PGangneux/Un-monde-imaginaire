#include <mpi.h>
#include <cmath>
#include <limits>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <algorithm>

#include <iostream>
#include <iomanip>
#include <sstream>
#include <string>
#include "simulation.hpp"
#include "affichage.hpp"

#include "monde.hpp"
#include "simulation.hpp"

void niveau1(struct monde *m)
{

    // Pour chaque île
    for (int i = 0; i < m->nb_iles; i++)
    {
        ile *ile = m->mes_iles[i];
        int nb_hab = ile->nb_hab;
        int nb_hab_maj = 0;

        // Indice de Gini : on ne fait que lire les revenus
        double somme_revenus = 0;
        double somme_diff_absolues = 0;

        for (int j = 0; j < nb_hab; j++)
        {
            if (ile->liste_hab[j]->age >= 18)
            {
                double rj = ile->liste_hab[j]->revenu;
                somme_revenus += rj;
                nb_hab_maj++;

                for (int k = j + 1; k < nb_hab; k++) // chaque paire une seule fois
                {
                    if (ile->liste_hab[k]->age >= 18)
                    {
                        somme_diff_absolues += 2.0 * fabs(rj - ile->liste_hab[k]->revenu);
                    }
                }
            }
        }

        // Calcul de l'indice de Gini pour l'île (av maj salires)
        if (somme_revenus != 0)
        {
            ile->gini = somme_diff_absolues / (2 * nb_hab_maj * somme_revenus);
        }
        else
        {
            ile->gini = 0; // évite la division par zéro
        }

        // Mise à jour des habitants
        for (int j = 0; j < nb_hab; j++)
        {
            habitant *h = ile->liste_hab[j];

            h->age += 1;
            h->revenu *= (1 + ile->inflation / 100.0);

            if (h->age == 18)
                h->revenu = 1000 + rand() % 9001;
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
    int local_voisine_num = ile_voisine_num - m->mes_iles[0]->num;
    if (ile->gini < m->mes_iles[local_voisine_num]->gini)
        increase_revenu(ile);
    else
        increase_revenu(m->mes_iles[local_voisine_num]);
}

void compare_update_iles_para(ile *ile, int pid_ile_voisine)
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

void casser_ponts_iles_para(ile *ile, int pid_ile_voisine, monde *m, int local_ile_num, int ile_voisine_num, int global_nb_iles)
{
    float mediane = revenu_mediant_ile(ile);
    float mediane_voisine;

    MPI_Sendrecv(&mediane, 1, MPI_FLOAT, pid_ile_voisine, 1, &mediane_voisine, 1, MPI_FLOAT, pid_ile_voisine, 1, MPI_COMM_WORLD, MPI_STATUS_IGNORE);

    if (verifier_casser_pont(mediane, mediane_voisine))
    {
        bool isIleSuperior = mediane > mediane_voisine;

        int result = isIleSuperior ? lancerDe(4) : lancerDe(2);
        int result_voisine;
        MPI_Sendrecv(&result, 1, MPI_INT, pid_ile_voisine, 2, &result_voisine, 1, MPI_INT, pid_ile_voisine, 2, MPI_COMM_WORLD, MPI_STATUS_IGNORE);

        bool do_casser_pont = isIleSuperior ? (result > result_voisine) : (result_voisine > result);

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
        compare_update_iles_para(ile, pid_ile_voisine);
}

void casser_ponts_iles(monde *m, int year, ile *ile, int ile_voisine_num, int pid_ile_voisine, int local_ile_num, int global_nb_iles, int pid)
{
    // Tous les 5 ans et on commence an 0
    if (year % 5 == 4)
    {
        if (pid_ile_voisine == pid)
            casser_ponts_iles_seq(ile, ile_voisine_num, m, local_ile_num, global_nb_iles);
        else
            casser_ponts_iles_para(ile, pid_ile_voisine, m, local_ile_num, ile_voisine_num, global_nb_iles);
    }
}

struct lien_voisine_ile
{
    int local;
    int num;
    int voisine;
    int pid_voisine;
};

bool avant(const lien_voisine_ile &x, const lien_voisine_ile &y)
{
    int xmin = min(x.num, x.voisine);
    int xmax = max(x.num, x.voisine);
    int ymin = min(y.num, y.voisine);
    int ymax = max(y.num, y.voisine);
    return (xmin != ymin) ? xmin < ymin : xmax < ymax;
}

void niveau2(struct monde *m, int year, int nb_proc, int pid, int global_nb_iles)
{
    // int premiere = pid * (global_nb_iles / nb_proc) + min(pid, global_nb_iles % nb_proc);

    vector<lien_voisine_ile> liens;
    for (int i = 0; i < m->nb_iles; i++)
    {
        ile *il = m->mes_iles[i];
        for (int v = 0; v < global_nb_iles; v++)
        {
            if (m->mat_adj[i * global_nb_iles + v] != 1)
                continue;
            int p = getIlePID(nb_proc, v, global_nb_iles);
            // pont entre deux îles locales : on ne le garde qu'une fois
            // (même condition que dans compare_update_iles_seq)
            if (p == pid && il->num < v)
                continue;
            liens.push_back({i, il->num, v, p});
        }
    }

    sort(liens.begin(), liens.end(), avant);

    for (const lien_voisine_ile &l : liens)
    {
        ile *il = m->mes_iles[l.local];
        compare_update_iles(m, il, l.voisine, l.pid_voisine, pid);
        casser_ponts_iles(m, year, il, l.voisine, l.pid_voisine, l.local, global_nb_iles, pid);
    }

    // for (int local_ile_num = 0; local_ile_num < m->nb_iles; local_ile_num++)
    // {
    //     struct ile *ile = m->mes_iles[local_ile_num];
    //     int nb_ponts = nb_ponts_ile(m, local_ile_num, global_nb_iles);
    //     int *indices_ponts = (int *)malloc(nb_ponts * sizeof(int));
    //     iles_voisines(indices_ponts, m, local_ile_num, global_nb_iles);

    //     for (int j = 0; j < nb_ponts; j++)
    //     {
    //         int ile_voisine_num = indices_ponts[j];

    //         int pid_ile_voisine = getIlePID(nb_proc, ile_voisine_num, global_nb_iles);

    //         compare_update_iles(m, ile, ile_voisine_num, pid_ile_voisine, pid);

    //         casser_ponts_iles(m, year, ile, ile_voisine_num, pid_ile_voisine, local_ile_num, global_nb_iles, pid);
    //     }
    //     free(indices_ponts);
    // }
}

float distance_euclidienne(const float v[3], const float centre[3])
{
    float somme = 0;
    for (int d = 0; d < 3; d++)
    {
        float ecart = v[d] - centre[d];
        somme += ecart * ecart;
    }
    return std::sqrt(somme);
}

// Retourne true si au moins une île a changé de groupe, tous processus confondus
bool attribution_groupes(const struct monde *m, const float centres[3][3],
                         const float mins[3], const float maxs[3],
                         std::vector<int> &groupes)
{
    int changement_local = 0;

    for (int i = 0; i < m->nb_iles; i++)
    {
        if (m->mes_iles[i]->nb_hab == 0)
            continue; // une île vide reste sans groupe (-1)

        float v[3];
        caracteristiques(m->mes_iles[i], mins, maxs, v);

        int meilleur = 0;
        float distance_min = distance_euclidienne(v, centres[0]);

        for (int c = 1; c < 3; c++)
        {
            float distance = distance_euclidienne(v, centres[c]);
            if (distance < distance_min)
            {
                distance_min = distance;
                meilleur = c;
            }
        }

        if (groupes[i] != meilleur)
        {
            groupes[i] = meilleur;
            changement_local = 1;
        }
    }

    int changement_global;
    MPI_Allreduce(&changement_local, &changement_global, 1, MPI_INT,
                  MPI_LOR, MPI_COMM_WORLD);
    return changement_global != 0;
}

void init_centre(const struct monde *m, float centres[3][3],
                 float revenu_min_g, float revenu_max_g,
                 float age_min, float age_max,
                 float gini_min, float gini_max)
{
    int rang;
    MPI_Comm_rank(MPI_COMM_WORLD, &rang);

    // Nombre total d'îles dans le monde
    int nb_local = m->nb_iles;
    int total = 0;
    MPI_Allreduce(&nb_local, &total, 1, MPI_INT, MPI_SUM, MPI_COMM_WORLD);

    if (total < 3)
    {
        fprintf(stderr, "init_centre : il faut au moins 3 iles au total\n");
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    // Position de ma première île = nombre d'îles des processus précédents
    // Elle suppose que les îles sont réparties par blocs dans l'ordre des processus
    // Elle suppose aussi qu'aucune île n'est vide.
    int debut = 0;
    MPI_Exscan(&nb_local, &debut, 1, MPI_INT, MPI_SUM, MPI_COMM_WORLD);
    if (rang == 0)
        debut = 0; // MPI_Exscan ne définit pas le résultat du processus 0

    // root tire 3 îles différentes parmi TOUTES les îles
    int indices[3];
    if (rang == root)
    {
        indices[0] = rand() % total;

        do
        {
            indices[1] = rand() % total;
        } while (indices[1] == indices[0]);

        do
        {
            indices[2] = rand() % total;
        } while (indices[2] == indices[0] || indices[2] == indices[1]);
    }
    MPI_Bcast(indices, 3, MPI_INT, root, MPI_COMM_WORLD);

    // Chaque processus remplit les centres dont il possède l'île
    for (int c = 0; c < 3; c++)
    {
        for (int d = 0; d < 3; d++)
            centres[c][d] = 0;

        int i = indices[c] - debut; // indice local
        if (i >= 0 && i < nb_local)
        {
            const struct ile *ilei = m->mes_iles[i];

            centres[c][0] = normaliser(moyenne_revenu(ilei), revenu_min_g, revenu_max_g);
            centres[c][1] = normaliser(moyenne_age(ilei), age_min, age_max);
            centres[c][2] = normaliser(ilei->gini, gini_min, gini_max);
        }
    }

    // Un seul processus remplit chaque centre, les autres ajoutent 0
    MPI_Allreduce(MPI_IN_PLACE, &centres[0][0], 9, MPI_FLOAT, MPI_SUM, MPI_COMM_WORLD);
}

void calcul_centres(const struct monde *m, float centres[3][3],
                    const float mins[3], const float maxs[3],
                    const std::vector<int> &groupes)
{
    float sommes[3][3] = {};
    int nb[3] = {};

    for (int i = 0; i < m->nb_iles; i++)
    {
        int g = groupes[i];
        if (g < 0)
            continue;

        float v[3];
        caracteristiques(m->mes_iles[i], mins, maxs, v);

        for (int d = 0; d < 3; d++)
            sommes[g][d] += v[d];
        nb[g]++;
    }

    // Additionne les contributions de tous les processus
    MPI_Allreduce(MPI_IN_PLACE, &sommes[0][0], 9, MPI_FLOAT, MPI_SUM, MPI_COMM_WORLD);
    MPI_Allreduce(MPI_IN_PLACE, nb, 3, MPI_INT, MPI_SUM, MPI_COMM_WORLD);

    for (int c = 0; c < 3; c++)
    {
        if (nb[c] == 0)
            continue; // groupe vide : on garde l'ancien centre

        for (int d = 0; d < 3; d++)
            centres[c][d] = sommes[c][d] / nb[c];
    }
}

void update_inflation(const struct monde *m, float centres[3][3], std::vector<int> groupes)
{
    // Numéros des groupes, à trier par Gini décroissant
    int ordre[3] = {0, 1, 2};

    std::sort(ordre, ordre + 3, [&centres](int a, int b)
              { return centres[a][2] > centres[b][2]; });

    // ordre[0] = groupe avec le plus GRAND Gini
    // ordre[1] = groupe intermédiaire
    // ordre[2] = groupe avec le plus PETIT Gini

    // Variation d'inflation de chaque groupe
    float variation[3];
    variation[ordre[0]] = -0.5f;
    variation[ordre[1]] = 0.0f;
    variation[ordre[2]] = 0.5f;

    // Chaque processus met à jour ses îles
    for (int i = 0; i < m->nb_iles; i++)
    {
        m->mes_iles[i]->inflation += variation[groupes[i]];
    }
}

void niveau3(struct monde *m)
{

    // Ordre : { revenu, âge, gini }
    const float mins[3] = {revenu_min_global(m), age_min_global(m), gini_min_global(m)};
    const float maxs[3] = {revenu_max_global(m), age_max_global(m), gini_max_global(m)};

    float centres[3][3];
    init_centre(m, centres,
                mins[0], maxs[0],
                mins[1], maxs[1],
                mins[2], maxs[2]);

    std::vector<int> groupes(m->nb_iles, -1); // -1 = pas encore attribuée

    const int max_iterations = 100; // sécurité
    for (int it = 0; it < max_iterations; it++)
    {
        if (!attribution_groupes(m, centres, mins, maxs, groupes))
            break; // plus aucun changement

        // MPI_Barrier(MPI_COMM_WORLD) inutile car dans attribution_groupe dejà present avec All_Reduce
        calcul_centres(m, centres, mins, maxs, groupes);
    }

    // Sauvegarde avant modification
    std::vector<float> ancienne_inflation(m->nb_iles);
    for (int i = 0; i < m->nb_iles; i++)
        ancienne_inflation[i] = m->mes_iles[i]->inflation;

    update_inflation(m, centres, groupes);

    // afficher_niveau3(m, centres, mins, maxs, groupes, ancienne_inflation);
}

void simulation(monde *local_monde, int pid, int nb_proc, int nb_year, int global_nb_iles)
{
    for (int year = 0; year < nb_year; year++)
    {
        // std::vector<photo_ile> avant = sauvegarder_niveau1(local_monde);
        niveau1(local_monde);
        // afficher_niveau1(local_monde, avant); // à faire avant niveau2
        niveau2(local_monde, year, nb_proc, pid, global_nb_iles);

        if ((year + 1) % 10 == 0)
        {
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