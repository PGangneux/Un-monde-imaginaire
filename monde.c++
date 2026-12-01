#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <mpi.h>
#include "monde.hpp"

struct monde *generation(const char *filename)
{

    struct monde *m = (struct monde *)malloc(sizeof(struct monde));

    ifstream f(filename);

    // Affichage d'une erreur si le fichier n'est pas trouvé
    if (!f)
    {
        cerr << "Fichier introuvable : " << filename << endl;
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    f >> m->nb_iles;
    int nb = m->nb_iles;
    m->mes_iles = (struct ile **)malloc(m->nb_iles * sizeof(struct ile *));

    for (int i = 0; i < nb; i++)
    {
        m->mes_iles[i] = (struct ile *)malloc(sizeof(struct ile));
        f >> (m->mes_iles[i])->num >> (m->mes_iles[i])->nom >> (m->mes_iles[i])->nb_hab;

        // On alloue juste le tableau de pointeurs d'habitants,
        // mais on laisse les habitants vides (NULL) pour l'instant (ils seront créés par les threads)
        m->mes_iles[i]->liste_hab = nullptr;
    }

    if (!f)
    {
        cerr << "Erreur de lecture du fichier" << endl;
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    m->mat_adj = (int *)calloc(nb * nb, sizeof(int));

    int nb_arete;
    f >> nb_arete;

    int a, b;
    for (int i = 0; i < nb_arete; i++)
    {
        f >> a >> b;

        if (a < 0 || a >= nb || b < 0 || b >= nb)
        {
            cerr << "Arete invalide : " << a << " " << b << endl;
            continue;
        }

        m->mat_adj[a * nb + b] = 1;
        m->mat_adj[b * nb + a] = 1;
    }

    m->inflation = inflation_initiale;

    return m;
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

struct monde *init_local_world(struct monde *m, int nb_proc, int pid)
{

    // Calcul du nombre d'îles par processus et du reste
    int nb_iles = m->nb_iles;
    // Le nombre minimal d'îles par processus
    int base = nb_iles / nb_proc;
    // Le nombre d'îles à répartir dans les processus
    int reste = nb_iles % nb_proc;

    // Pour les processus dont l'id est inférieur au reste,
    // on ajoute une île à leur monde local
    bool contientReste = pid < reste;

    // Indice de la première île à ajouter au processus
    int debut = pid * base + (contientReste ? pid : reste);
    // Indice de la dernière île
    int fin = debut + base + (contientReste ? 1 : 0); // exclu

    int local_nb_iles = fin - debut;

    struct monde *local_monde = (struct monde *)malloc(sizeof(struct monde));
    local_monde->inflation = m->inflation;
    local_monde->nb_iles = local_nb_iles;

    // copie partielle de la matrice : local_nb_iles * nb_iles
    // Relation des îles du monde local avec toutes les îles du monde global

    local_monde->mat_adj = (int *)malloc(local_nb_iles * nb_iles * sizeof(int));
    for (int i = 0; i < local_nb_iles; i++)
        for (int j = 0; j < nb_iles; j++)
        {
            int adjacence_ij = m->mat_adj[(debut + i) * nb_iles + j];
            local_monde->mat_adj[i * nb_iles + j] = adjacence_ij;
        }

    // copie des îles locales
    local_monde->mes_iles = (struct ile **)malloc(local_monde->nb_iles * sizeof(struct ile *));
    for (int i = 0; i < local_monde->nb_iles; i++)
    {
        local_monde->mes_iles[i] = (struct ile *)malloc(sizeof(struct ile));
        *(local_monde->mes_iles[i]) = *(m->mes_iles[debut + i]); // copie des champs (num, nom, nb_hab...)
        // local_monde->mes_iles[i]->liste_hab = nullptr;           // ne pas partager le tableau de mm
        creation_habitants(local_monde->mes_iles[i]); // alloue liste_hab + habitants
    }

    return local_monde;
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
        if (ilei->liste_hab[j]->revenu >= 18){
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


void show(int pid, int nb_proc, struct monde *m)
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

            affichage_monde(m);

            cout << "Fin du processus " << pid << endl;
            cout << endl;
            cout.flush();
        }
    }
}

void affichage_ile(struct ile *ile)
{
    cout << ile->nom << "->" << ile->nb_hab << " habitants:" << endl;
    for (int i = 0; i < ile->nb_hab; i++)
    {
        affichage_habitant(ile->liste_hab[i]);
        cout << endl;
    }
    cout << "inflation : " << ile->inflation << endl;
    cout << "indice de Gini : " << ile->gini << endl;
}

void affichage_monde(struct monde *m)
{
    cout << m->nb_iles << " iles dans ce monde :" << endl;
    for (int i = 0; i < m->nb_iles; i++)
        affichage_ile(m->mes_iles[i]);
    cout << "connectivité : " << endl;
    for (int i = 0; i < m->nb_iles; i++)
    {
        for (int j = 0; j < m->nb_iles; j++)
            cout << m->mat_adj[i * m->nb_iles + j] << " ";
        cout << endl;
    }
}

void affichage_habitant(struct habitant *h)
{
    cout << h->nom << " \t" << h->age << " ans \t(" << h->revenu << "€)";
}

void liberer_habitant(ile *il, int ind)
{
    {
        free(il->liste_hab[ind]);
        il->liste_hab[ind] = NULL;
    }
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
    {
        liberer_ile(m, ind);
    }
    free((*m)->mes_iles);
    (*m)->mes_iles = NULL;
    free((*m)->mat_adj);
    (*m)->mat_adj = NULL;
    free(*m);
    *m = NULL;
}
