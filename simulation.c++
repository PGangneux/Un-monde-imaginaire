#include <mpi.h>
#include <cmath>
#include <limits>
#include <vector>
#include <cstdio>
#include <cstdlib>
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


// Ramène une valeur entre 0 et 1
float normaliser(float valeur, float min, float max)
{
    if (max == min)
        return 0; // évite la division par zéro
    return (valeur - min) / (max - min);
}

// Plus petit revenu moyen parmi les îles de TOUS les processus
float revenu_min_global(const struct monde *m)
{
    float min_local = std::numeric_limits<float>::max();

    for (int i = 0; i < m->nb_iles; i++)
    {
        const struct ile *ilei = m->mes_iles[i];
        if (ilei->nb_hab == 0)
            continue; // une île vide ne doit pas imposer un minimum à 0

        float moyenne = moyenne_revenu(ilei);
        if (moyenne < min_local)
            min_local = moyenne;
    }

    float min_global;
    MPI_Allreduce(&min_local, &min_global, 1, MPI_FLOAT, MPI_MIN, MPI_COMM_WORLD);
    return min_global;
}

// Plus grand revenu moyen parmi les îles de TOUS les processus
float revenu_max_global(const struct monde *m)
{
    float max_local = std::numeric_limits<float>::lowest();

    for (int i = 0; i < m->nb_iles; i++)
    {
        const struct ile *ilei = m->mes_iles[i];

        float moyenne = moyenne_revenu(ilei);
        if (moyenne > max_local)
            max_local = moyenne;
    }

    float max_global;
    MPI_Allreduce(&max_local, &max_global, 1, MPI_FLOAT, MPI_MAX, MPI_COMM_WORLD);
    return max_global;
}

// Plus petit age moyen parmi les îles de TOUS les processus
float age_min_global(const struct monde *m)
{
    float min_local = std::numeric_limits<float>::max();

    for (int i = 0; i < m->nb_iles; i++)
    {
        const struct ile *ilei = m->mes_iles[i];
        if (ilei->nb_hab == 0)
            continue; // une île vide ne doit pas imposer un minimum à 0

        float moyenne = moyenne_age(ilei);
        if (moyenne < min_local)
            min_local = moyenne;
    }

    float min_global;
    MPI_Allreduce(&min_local, &min_global, 1, MPI_FLOAT, MPI_MIN, MPI_COMM_WORLD);
    return min_global;
}

// Plus grand age moyen parmi les îles de TOUS les processus
float age_max_global(const struct monde *m)
{
    float max_local = std::numeric_limits<float>::lowest();

    for (int i = 0; i < m->nb_iles; i++)
    {
        const struct ile *ilei = m->mes_iles[i];

        float moyenne = moyenne_age(ilei);
        if (moyenne > max_local)
            max_local = moyenne;
    }

    float max_global;
    MPI_Allreduce(&max_local, &max_global, 1, MPI_FLOAT, MPI_MAX, MPI_COMM_WORLD);
    return max_global;
}

// Plus petit Gini parmi les îles de TOUS les processus
float gini_min_global(const struct monde *m)
{
    float min_local = std::numeric_limits<float>::max();

    for (int i = 0; i < m->nb_iles; i++)
    {
        const struct ile *ilei = m->mes_iles[i];
        if (ilei->nb_hab == 0)
            continue;

        float gini = ilei->gini;
        if (gini < min_local)
            min_local = gini;
    }

    float min_global;
    MPI_Allreduce(&min_local, &min_global, 1, MPI_FLOAT, MPI_MIN, MPI_COMM_WORLD);
    return min_global;
}

// Plus grand Gini parmi les îles de TOUS les processus
float gini_max_global(const struct monde *m)
{
    float max_local = std::numeric_limits<float>::lowest();

    for (int i = 0; i < m->nb_iles; i++)
    {
        const struct ile *ilei = m->mes_iles[i];
        if (ilei->nb_hab == 0)
            continue;

        float gini = ilei->gini;
        if (gini > max_local)
            max_local = gini;
    }

    float max_global;
    MPI_Allreduce(&max_local, &max_global, 1, MPI_FLOAT, MPI_MAX, MPI_COMM_WORLD);
    return max_global;
}


// v = { revenu, âge, gini } normalisés d'une île
void caracteristiques(const struct ile *il, const float mins[3],
                      const float maxs[3], float v[3])
{
    v[0] = normaliser(moyenne_revenu(il), mins[0], maxs[0]);
    v[1] = normaliser(moyenne_age(il), mins[1], maxs[1]);
    v[2] = normaliser(il->gini, mins[2], maxs[2]);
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
                         std::vector<int> &groupe)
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

        if (groupe[i] != meilleur)
        {
            groupe[i] = meilleur;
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

    // Seul root choisit les centres
    if (rang == root)
    {
        if (m->nb_iles < 3)
        {
            fprintf(stderr, "init_centre : root doit avoir au moins 3 iles\n");
            MPI_Abort(MPI_COMM_WORLD, 1);
        }

        // 3 îles aléatoires et différentes
        // todo le faire sur toute les iles du monde
        int indices[3];
        indices[0] = rand() % m->nb_iles;

        do
        {
            indices[1] = rand() % m->nb_iles;
        } while (indices[1] == indices[0]);

        do
        {
            indices[2] = rand() % m->nb_iles;
        } while (indices[2] == indices[0] || indices[2] == indices[1]);


        // centres[c] = { revenu, âge, gini } normalisés
        for (int c = 0; c < 3; c++)
        {
            const struct ile *ilei = m->mes_iles[indices[c]];

            centres[c][0] = normaliser(moyenne_revenu(ilei), revenu_min_g, revenu_max_g);
            centres[c][1] = normaliser(moyenne_age(ilei), age_min, age_max);
            centres[c][2] = normaliser(ilei->gini, gini_min, gini_max);
        }
    }

    // Appelé par TOUS les processus : root envoie, les autres reçoivent
    MPI_Bcast(&centres[0][0], 9, MPI_FLOAT, root, MPI_COMM_WORLD);
}

void calcul_centres(const struct monde *m, float centres[3][3],
                    const float mins[3], const float maxs[3],
                    const std::vector<int> &groupe)
{
    float sommes[3][3] = {};
    int nb[3] = {};

    for (int i = 0; i < m->nb_iles; i++)
    {
        int g = groupe[i];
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

void  niveau3(struct monde *m)
{
    // Ordre : { revenu, âge, gini }
    const float mins[3] = {revenu_min_global(m), age_min_global(m), gini_min_global(m)};
    const float maxs[3] = {revenu_max_global(m), age_max_global(m), gini_max_global(m)};

    float centres[3][3];
    init_centre(m, centres,
                mins[0], maxs[0],
                mins[1], maxs[1],
                mins[2], maxs[2]);

    std::vector<int> groupe(m->nb_iles, -1); // -1 = pas encore attribuée

    const int max_iterations = 100; // sécurité
    for (int it = 0; it < max_iterations; it++)
    {
        if (!attribution_groupes(m, centres, mins, maxs, groupe))
            break; // plus aucun changement

        calcul_centres(m, centres, mins, maxs, groupe);
    }
}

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