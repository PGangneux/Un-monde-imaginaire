#ifndef MONDE_HPP
#define MONDE_HPP

#include <stdlib.h>
#include <fstream>
#include <iostream>
#include <string.h>

using namespace std;

extern int root; // déclaration : la variable existe dans un .cpp

#define inflation_initiale 2.5
#define revenu_min 1.0
#define revenu_max 10.0

struct habitant
{
    char nom[32];
    int age;
    float revenu;
};
struct ile
{
    int num;
    char nom[10];
    int nb_hab;
    struct habitant **liste_hab;
    float gini;      // L'indice de Gini à partir du revenu mensuel
    int surface;     // La surface en hectare (ha)
    float inflation; // une inflation locale à l'île
};
struct monde
{
    struct ile **mes_iles; // pour la liste des îles
    int nb_iles;
    int *mat_adj;    // la matrice d'adjacence (comment les îles sont connectées).
    float inflation; // une inflation initiale pour toutes les îes (en pourcent)
};

struct monde *generation(const char *filename, int nb_proc, int pid, int root);

void loadfile(const char *filename, int &global_nb_iles, ile *&global_iles, int *&global_mat_adj);

void share_datas(int &global_nb_iles, int root, int nb_proc, int pid, monde *local_monde, ile *global_iles, int *global_mat_adj);

void creation_habitants(struct ile *ile_ptr);

void update_habitant(struct ile *ile_ptr, int index);

float revenu_mediant_ile(struct ile *ile);

int nb_ponts_ile(struct monde *m, int local_ile_num, int global_nb_iles);

void iles_voisines(int *indices_ponts, struct monde *m, int local_ile_num, int global_nb_iles);

void increase_revenu(ile *ile);

void casser_pont(monde *m, int local_ile_num, int ile_voisine_num, int global_nb_iles);

void show(int pid, int nb_proc, struct monde *m, int global_nb_iles);

void affichage_monde(struct monde *m, int global_nb_iles);

void affichage_mat_adj(int *global_mat_adj, int local_nb_iles, int global_nb_iles);

void affichage_ile(struct ile *ile);

void affichage_habitant(struct habitant *h);

void liberer_monde(struct monde **m);

float moyenne_revenu(const struct ile *ilei);

float moyenne_age(const struct ile *ilei);

float normaliser(float valeur, float min, float max);

float revenu_min_global(const struct monde *m);
float revenu_max_global(const struct monde *m);

float age_min_global(const struct monde *m);
float age_max_global(const struct monde *m);

float gini_min_global(const struct monde *m);
float gini_max_global(const struct monde *m);

void caracteristiques(const struct ile *il, const float mins[3],
                      const float maxs[3], float v[3]);

void liberer_habitant(struct ile *il, int ind);

void liberer_ile(struct monde **m, int i);

#endif