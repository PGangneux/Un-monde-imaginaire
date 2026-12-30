#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <mpi.h>
#include "monde.hpp"
#include <algorithm>

// Construit les mondes locaux
struct monde *generation(const char *filename, int nb_proc, int pid, int root)
{
    struct monde *local_monde = (struct monde *)malloc(sizeof(struct monde));

    int global_nb_iles;
    ile *global_iles;
    int *global_mat_adj;

    if (pid == root)
        loadfile(filename, global_nb_iles, global_iles, global_mat_adj);

    share_datas(global_nb_iles, root, nb_proc, pid, local_monde, global_iles, global_mat_adj);

    for (int i = 0; i < local_monde->nb_iles; i++){
        creation_habitants(local_monde->mes_iles[i]); // alloue liste_hab + habitants
        local_monde->mes_iles[i]->inflation = local_monde->inflation; // chaque ile initialise son inflatrion
    }

    return local_monde;
}

// Charge le fichier dans les données globales (root)
void loadfile(const char *filename, int &global_nb_iles, ile *&global_iles, int *&global_mat_adj)
{
    {
        ifstream f(filename);

        // Affichage d'une erreur si le fichier n'est pas trouvé
        if (!f)
        {
            cerr << "Fichier introuvable : " << filename << endl;
            MPI_Abort(MPI_COMM_WORLD, 1);
        }

        f >> global_nb_iles;

        global_iles = (struct ile *)malloc(global_nb_iles * sizeof(struct ile));

        for (int ind = 0; ind < global_nb_iles; ind++)
            f >> (global_iles[ind]).num >> (global_iles[ind]).nom >> (global_iles[ind]).nb_hab;

        global_mat_adj = (int *)calloc(global_nb_iles * global_nb_iles, sizeof(int));

        int nb_arete;
        f >> nb_arete;

        int a, b;
        for (int i = 0; i < nb_arete; i++)
        {
            f >> a >> b;

            if (a < 0 || a >= global_nb_iles || b < 0 || b >= global_nb_iles)
            {
                cerr << "Arete invalide : " << a << " " << b << endl;
                continue;
            }

            global_mat_adj[a * global_nb_iles + b] = 1;
            global_mat_adj[b * global_nb_iles + a] = 1;
        }
    }
}

// Partage les données et réparti les îles dans les processus
void share_datas(int &global_nb_iles, int root, int nb_proc, int pid, monde *local_monde, ile *global_iles, int *global_mat_adj)
{
    MPI_Bcast(&global_nb_iles, 1, MPI_INT, root, MPI_COMM_WORLD);

    // Partage des îles et de la matrice

    int quotient = global_nb_iles / nb_proc;
    int reste = global_nb_iles % nb_proc;

    int local_nb_iles = quotient + (pid < reste ? 1 : 0);
    int local_mat_size = local_nb_iles * global_nb_iles;

    local_monde->nb_iles = local_nb_iles;
    local_monde->mes_iles = (struct ile **)malloc(local_nb_iles * sizeof(struct ile *));
    for (int i = 0; i < local_nb_iles; i++)
        local_monde->mes_iles[i] = (ile *)malloc(sizeof(ile));
    local_monde->mat_adj = (int *)malloc(local_mat_size * sizeof(int));

    int *sendcounts = (int *)malloc(nb_proc * sizeof(ile));
    int *displs = (int *)malloc(nb_proc * sizeof(ile));

    int offset = 0;

    if (pid == root)
        for (int p = 0; p < nb_proc; p++)
        {
            sendcounts[p] = (quotient + (p < reste ? 1 : 0)) * sizeof(ile);
            displs[p] = offset;
            offset += sendcounts[p];
        }

    // On a besoin des données des îles et local_monde->mes_iles et un tableau d'adresses, on a besoin de créer un buffer intermédiare
    ile *buffer_local = (ile *)malloc(local_nb_iles * sizeof(ile));

    MPI_Scatterv(global_iles, sendcounts, displs, MPI_BYTE, buffer_local, local_nb_iles * sizeof(ile), MPI_BYTE, root, MPI_COMM_WORLD);

    for (int i = 0; i < local_nb_iles; i++)
        *local_monde->mes_iles[i] = buffer_local[i];

    free(buffer_local);

    if (pid == root)
        for (int p = 0; p < nb_proc; p++)
        {
            int nb_lignes = quotient + (p < reste ? 1 : 0);
            int premiere_ligne = p * quotient + (p < reste ? p : reste);

            sendcounts[p] = nb_lignes * global_nb_iles;
            displs[p] = premiere_ligne * global_nb_iles;
        }

    MPI_Scatterv(global_mat_adj, sendcounts, displs, MPI_INT, local_monde->mat_adj, local_mat_size, MPI_INT, root, MPI_COMM_WORLD);

    free(sendcounts);
    free(displs);

    local_monde->inflation = inflation_initiale;

    if (pid == root)
    {
        free(global_iles);
        free(global_mat_adj);
    }
}

// On prend un pointeur sur l'île pour modifier directement la vraie île
void creation_habitants(struct ile *ile_ptr)
{
    ile_ptr->liste_hab = (struct habitant **)malloc(ile_ptr->nb_hab * sizeof(struct habitant *));

    for (int i = 0; i < ile_ptr->nb_hab; i++)
    {
        habitant *h = (struct habitant *)malloc(sizeof(struct habitant));
        ile_ptr->liste_hab[i] = h;

        snprintf(h->nom, sizeof(h->nom), "%s_%d", ile_ptr->nom, i);

        h->age = rand() % 100 + 1;
        h->revenu = (h->age < 18) ? 0 : 1000 + rand() % 9001;
    }
}

// mets à jour le nom, l'âge et le revenu d'un habitant spécifique sur une île donnée
// sert pour la mort et la naissance d'un habitant
void update_habitant(struct ile *ile_ptr, int index)
{
    habitant *h = ile_ptr->liste_hab[index];
    snprintf(h->nom, sizeof(h->nom), "%s_%d", ile_ptr->nom, index);
    h->age = 0;
    h->revenu = 0;
}

/// @brief Détermine si un habitant est majeur
/// @param habitant 
/// @return 
bool is_majeur(struct habitant *habitant)
{
    return habitant->age >= 18;
}

/// @brief Recupère le nombre d'habitants majeurs d'une île
/// @param ile 
/// @return 
int nb_majeurs(struct ile *ile)
{
    int total = 0;
    for (int i = 0; i < ile->nb_hab; i++)
        if (is_majeur(ile->liste_hab[i]))
            total++;
    return total;
}

/// @brief Récupère la liste des revenus des habitants majeurs d'une île
/// @param ile 
/// @param revenus 
void revenus_majeurs(struct ile *ile, float *revenus)
{
    int ind_maj = 0;
    for (int i = 0; i < ile->nb_hab; i++)
        if (is_majeur(ile->liste_hab[i]))
        {
            revenus[ind_maj] = ile->liste_hab[i]->revenu;
            ind_maj++;
        }
}

/// @brief Récupère le revenu médiant d'une île
/// @param ile 
/// @return 
float revenu_mediant_ile(struct ile *ile)
{
    int nb_maj = nb_majeurs(ile);
    float *revenus = (float *)malloc(nb_maj * sizeof(float));
    revenus_majeurs(ile, revenus);
    // Tri des revenus pour trouver la médiane
    sort(revenus, revenus + nb_maj);
    float mediane;
    if (nb_maj % 2 == 0)
        mediane = (revenus[nb_maj / 2 - 1] + revenus[nb_maj / 2]) / 2.0;
    else
        mediane = revenus[nb_maj / 2];
    free(revenus);
    return mediane;
}

int nb_ponts_ile(struct monde *m, int local_ile_num, int global_nb_iles)
{
    int start = local_ile_num * global_nb_iles;
    int nb_ponts = 0;
    for (int j = 0; j < global_nb_iles; j++)
        if (m->mat_adj[start + j] == 1)
            nb_ponts++;
    return nb_ponts;
}

void iles_voisines(int *indices_ponts, struct monde *m, int local_ile_num, int global_nb_iles)
{
    int start = local_ile_num * global_nb_iles;
    int index = 0;
    for (int num_ile = 0; num_ile < global_nb_iles; num_ile++)
        if (m->mat_adj[start + num_ile] == 1)
        {
            indices_ponts[index] = num_ile;
            index++;
        }
}

void increase_revenu(ile *ile)
{
    for (int k = 0; k < ile->nb_hab; k++)
    {
        habitant *h = ile->liste_hab[k];
        if (h->age >= 18 && h->age < 25)
            h->revenu *= 1.05;
    }
}

void casser_pont(monde *m, int local_ile_num, int ile_voisine_num, int global_nb_iles)
{
    m->mat_adj[local_ile_num * global_nb_iles + ile_voisine_num] = 0;
}

// Ramène une valeur entre 0 et 1
float normaliser(float valeur, float min, float max)
{
    if (max == min)
        return 0; // évite la division par zéro
    return (valeur - min) / (max - min);
}


// Revenu moyen d'une île
// todo ne pas compter les enfants de moins de 18 ans
float moyenne_revenu(const struct ile *ilei)
{
    if (ilei->nb_hab == 0)
        return 0;

    int nb_per_maj = 0;
    float somme = 0;
    for (int j = 0; j < ilei->nb_hab; j++)
    {
        if (ilei->liste_hab[j]->age >= 18){
            somme += ilei->liste_hab[j]->revenu;
            nb_per_maj += 1;
        }
    }
    if (nb_per_maj == 0) return 0;
    return somme / nb_per_maj;
}

float moyenne_age(const struct ile *ilei)
{
    if (ilei->nb_hab == 0)
        return 0;

    float somme = 0;
    for (int j = 0; j < ilei->nb_hab; j++)
    {
        somme += ilei->liste_hab[j]->age;
    }
    return somme / ilei->nb_hab;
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


void show(int pid, int nb_proc, struct monde *m, int global_nb_iles)
{
    for (int p = 0; p < nb_proc; p++)
    {

        MPI_Barrier(MPI_COMM_WORLD);

        if (pid == p)
        {
            cout << endl;
            cout << "====================================" << endl;
            cout << "       PROCESSUS " << pid << endl;
            cout << "====================================" << endl;

            affichage_monde(m, global_nb_iles);

            cout << "Fin du processus " << pid << endl;
            cout << endl;
            cout.flush();
        }
    }
}

void affichage_ile(struct ile *ile)
{
    cout << ile->num << ": " << ile->nom << "->" << ile->nb_hab << " habitants:" << endl;
    for (int i = 0; i < ile->nb_hab; i++)
    {
        affichage_habitant(ile->liste_hab[i]);
        cout << endl;
    }
    cout << "inflation : " << ile->inflation << endl;
    cout << "indice de Gini : " << ile->gini << endl;
}

void affichage_mat_adj(int *global_mat_adj, int local_nb_iles, int global_nb_iles)
{
    for (int i = 0; i < local_nb_iles; i++)
    {
        for (int j = 0; j < global_nb_iles; j++)
            cout << global_mat_adj[i * global_nb_iles + j] << " ";
        cout << endl;
    }
}

void affichage_monde(struct monde *m, int global_nb_iles)
{
    cout << m->nb_iles << " iles dans ce monde :" << endl;
    for (int i = 0; i < m->nb_iles; i++)
        affichage_ile(m->mes_iles[i]);
    cout << "connectivité : " << endl;
    affichage_mat_adj(m->mat_adj, m->nb_iles, global_nb_iles);
}

void affichage_habitant(struct habitant *h)
{
    cout << h->nom << " \t" << h->age << " ans \t(" << h->revenu << "€)";
}

void liberer_habitant(ile *il, int ind)
{
    free(il->liste_hab[ind]);
    il->liste_hab[ind] = NULL;
}

void liberer_ile(monde **m, int i)
{
    struct ile *ile = (*m)->mes_iles[i];
    if (ile->liste_hab)
    {
        for (int ind = 0; ind < ile->nb_hab; ind++)
            liberer_habitant(ile, ind);
        free(ile->liste_hab);
        ile->liste_hab = NULL;
    }
    free(ile);
}

void liberer_monde(struct monde **m)
{
    for (int ind = 0; ind < (*m)->nb_iles; ind++)
        liberer_ile(m, ind);
    free((*m)->mes_iles);
    (*m)->mes_iles = NULL;
    free((*m)->mat_adj);
    (*m)->mat_adj = NULL;
    free(*m);
    *m = NULL;
}
