#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <mpi.h>
#include "affichage.hpp"
#include "simulation.hpp"

std::vector<photo_ile> sauvegarder_niveau1(const struct monde *m)
{
    std::vector<photo_ile> photos(m->nb_iles);

    for (int i = 0; i < m->nb_iles; i++)
    {
        const struct ile *il = m->mes_iles[i];

        for (int j = 0; j < il->nb_hab; j++)
        {
            photos[i].ages.push_back(il->liste_hab[j]->age);
            photos[i].revenus.push_back(il->liste_hab[j]->revenu);
        }
    }

    return photos;
}

// --- Gini de référence, calculé autrement que dans niveau1 (par tri) ---
static double gini_reference(std::vector<double> r) // copie volontaire
{
    std::sort(r.begin(), r.end());

    const int n = static_cast<int>(r.size());
    double somme = 0, pondere = 0;

    for (int i = 0; i < n; i++)
    {
        somme += r[i];
        pondere += (2.0 * i - n + 1) * r[i];
    }

    return somme > 0 ? pondere / (n * somme) : 0.0;
}

void afficher_niveau1(const struct monde *m, const std::vector<photo_ile> &avant)
{
    int rang, nb_proc;
    MPI_Comm_rank(MPI_COMM_WORLD, &rang);
    MPI_Comm_size(MPI_COMM_WORLD, &nb_proc);

    int erreurs_local = 0;

    // --- Chaque processus prépare ses lignes ---
    std::ostringstream texte;
    texte << std::fixed;

    for (int i = 0; i < m->nb_iles; i++)
    {
        const struct ile *il = m->mes_iles[i];
        const int n = static_cast<int>(avant[i].ages.size());

        texte << std::left << std::setw(5) << rang
              << std::setw(11) << il->nom << std::right;

        // --- Vérification 1 : population constante ---
        if (il->nb_hab != n)
        {
            texte << "  ERREUR population : " << n << " -> " << il->nb_hab << "\n";
            erreurs_local++;
            continue;
        }

        // --- Vérification 2 : Gini (sur les revenus d'avant) ---
        std::vector<double> revenus_majeurs;
        for (int j = 0; j < n; j++)
            if (avant[i].ages[j] >= 18)
                revenus_majeurs.push_back(avant[i].revenus[j]);

        const double ref = gini_reference(revenus_majeurs);
        const bool gini_ok = std::fabs(il->gini - ref) <= 1e-4 && il->gini >= 0 && il->gini <= 1;

        // --- Vérifications 3 et 4 : âges et revenus ---
        int nb_remplaces = 0;
        int nb_majeurs = 0;
        int erreurs_revenu = 0;

        for (int j = 0; j < n; j++)
        {
            const habitant *h = il->liste_hab[j];

            // Âge différent de l'ancien + 1 : habitant supposé remplacé
            if (h->age != avant[i].ages[j] + 1)
            {
                nb_remplaces++;
                continue;
            }

            if (h->age == 18)
            {
                nb_majeurs++;
                if (h->revenu < 1000 || h->revenu > 10000)
                    erreurs_revenu++;
            }
            else
            {
                const double attendu =
                    avant[i].revenus[j] * (1 + il->inflation / 100.0);

                if (std::fabs(h->revenu - attendu) >
                    1e-4 * std::max(1.0, std::fabs(attendu)))
                    erreurs_revenu++;
            }
        }

        const int max_morts = static_cast<int>(std::round(n * 0.05));
        const bool morts_ok = nb_remplaces <= max_morts;
        const bool ok = gini_ok && morts_ok && erreurs_revenu == 0;

        if (!ok)
            erreurs_local++;

        texte << std::setw(7) << n
              << std::setprecision(5)
              << std::setw(10) << il->gini
              << std::setw(10) << ref
              << std::setprecision(3)
              << std::setw(8) << il->inflation
              << std::setw(7) << nb_remplaces
              << std::setw(5) << max_morts
              << std::setw(5) << nb_majeurs
              << std::setw(9) << erreurs_revenu
              << "  " << (gini_ok ? "OK    " : "ERREUR")
              << "  " << (morts_ok ? "OK    " : "ERREUR")
              << "  " << (erreurs_revenu == 0 ? "OK" : "ERREUR") << "\n";
    }

    // --- Total des îles en erreur (collectif) ---
    int erreurs_global = 0;
    MPI_Allreduce(&erreurs_local, &erreurs_global, 1, MPI_INT, MPI_SUM,
                  MPI_COMM_WORLD);

    std::string lignes = texte.str();

    // --- Les autres processus envoient leur texte à root ---
    if (rang != root)
    {
        MPI_Send(lignes.c_str(), static_cast<int>(lignes.size()), MPI_CHAR,
                 root, 0, MPI_COMM_WORLD);
        return;
    }

    // --- Seul root affiche ---
    std::cout << "\n================ NIVEAU 1 ================\n";
    std::cout << "Proc Ile           Hab      Gini  Gini ref    Infl"
              << "  Rempl  Max  18a  Err rev  Gini    Morts   Revenus\n";

    for (int p = 0; p < nb_proc; p++)
    {
        if (p == root)
        {
            std::cout << lignes;
            continue;
        }

        MPI_Status status;
        MPI_Probe(p, 0, MPI_COMM_WORLD, &status);

        int taille;
        MPI_Get_count(&status, MPI_CHAR, &taille);

        std::vector<char> recu(taille);
        MPI_Recv(recu.data(), taille, MPI_CHAR, p, 0,
                 MPI_COMM_WORLD, MPI_STATUS_IGNORE);

        std::cout.write(recu.data(), taille);
    }

    std::cout << "\nIles en erreur : " << erreurs_global
              << (erreurs_global == 0 ? "  -> TOUT EST OK" : "  -> ERREUR") << "\n";
    std::cout << "==========================================\n"
              << std::endl;
}

// fonction realiser avec claude
void afficher_niveau3(const struct monde *m, const float centres[3][3],
                      const float mins[3], const float maxs[3],
                      const std::vector<int> &groupes,
                      const std::vector<float> &ancienne_inflation)
{
    int rang, nb_proc;
    MPI_Comm_rank(MPI_COMM_WORLD, &rang);
    MPI_Comm_size(MPI_COMM_WORLD, &nb_proc);

    // --- Vérification 1 : chaque centre est la moyenne de son groupe ---
    float verif[3][3];
    std::copy(&centres[0][0], &centres[0][0] + 9, &verif[0][0]);
    calcul_centres(m, verif, mins, maxs, groupes); // collectif

    bool centres_ok = true;
    for (int c = 0; c < 3; c++)
        for (int d = 0; d < 3; d++)
            if (std::fabs(verif[c][d] - centres[c][d]) > 1e-5f)
                centres_ok = false;

    // --- Nombre d'îles par groupe ---
    int nb_local[3] = {};
    int nb_global[3] = {};
    for (int i = 0; i < m->nb_iles; i++)
        if (groupes[i] >= 0)
            nb_local[groupes[i]]++;
    MPI_Allreduce(nb_local, nb_global, 3, MPI_INT, MPI_SUM, MPI_COMM_WORLD);

    // --- Chaque processus prépare ses lignes ---
    std::ostringstream texte;
    texte << std::fixed << std::setprecision(3);

    for (int i = 0; i < m->nb_iles; i++)
    {
        const struct ile *il = m->mes_iles[i];

        texte << std::left << std::setw(5) << rang
              << std::setw(11) << il->nom << std::right;

        if (groupes[i] < 0)
        {
            texte << "  (ile vide)\n";
            continue;
        }

        float v[3];
        caracteristiques(il, mins, maxs, v);

        float dist[3];
        for (int c = 0; c < 3; c++)
            dist[c] = distance_euclidienne(v, centres[c]);

        // --- Vérification 2 : l'île est dans le groupe le plus proche ---
        int g = groupes[i];
        bool ok = dist[g] <= dist[0] && dist[g] <= dist[1] && dist[g] <= dist[2];

        texte << std::setw(10) << moyenne_revenu(il)
              << std::setw(8) << moyenne_age(il)
              << std::setw(7) << il->gini
              << std::setw(8) << dist[0]
              << std::setw(7) << dist[1]
              << std::setw(7) << dist[2]
              << std::setw(4) << g
              << std::setw(9) << ancienne_inflation[i]
              << " -> " << std::setw(6) << il->inflation
              << "  " << (ok ? "OK" : "ERREUR") << "\n";
    }

    std::string lignes = texte.str();

    // --- Les autres processus envoient leur texte à root ---
    if (rang != root)
    {
        MPI_Send(lignes.c_str(), static_cast<int>(lignes.size()), MPI_CHAR,
                 root, 0, MPI_COMM_WORLD);
        return;
    }

    // --- Seul root affiche ---
    std::cout << std::fixed << std::setprecision(3);
    std::cout << "\n================ NIVEAU 3 ================\n";
    std::cout << "\nCENTRES (valeurs reelles)\n";
    std::cout << "Grp  Nb iles    Revenu     Age   Gini  Gini norm.\n";

    // Affichés par Gini décroissant
    int ordre[3] = {0, 1, 2};
    std::sort(ordre, ordre + 3, [&centres](int a, int b)
              { return centres[a][2] > centres[b][2]; });

    for (int k = 0; k < 3; k++)
    {
        int c = ordre[k];
        std::cout << std::setw(3) << c << std::setw(9) << nb_global[c];

        // largeur des colonnes : revenu, âge, gini
        const int largeur[3] = {10, 8, 7};
        for (int d = 0; d < 3; d++)
            std::cout << std::setw(largeur[d])
                      << mins[d] + centres[c][d] * (maxs[d] - mins[d]);

        std::cout << std::setw(12) << centres[c][2] << "\n";
    }

    std::cout << "\nILES\n";
    std::cout << "Proc Ile            Revenu     Age   Gini"
              << "      d0     d1     d2 Grp  Inflation (avant -> apres)\n";

    for (int p = 0; p < nb_proc; p++)
    {
        if (p == root)
        {
            std::cout << lignes;
            continue;
        }

        MPI_Status status;
        MPI_Probe(p, 0, MPI_COMM_WORLD, &status);

        int taille;
        MPI_Get_count(&status, MPI_CHAR, &taille);

        std::vector<char> recu(taille);
        MPI_Recv(recu.data(), taille, MPI_CHAR, p, 0,
                 MPI_COMM_WORLD, MPI_STATUS_IGNORE);

        std::cout.write(recu.data(), taille);
    }

    std::cout << "\nCentres = moyenne de leur groupe : "
              << (centres_ok ? "OK" : "ERREUR") << "\n";
    std::cout << "==========================================\n"
              << std::endl;
}
