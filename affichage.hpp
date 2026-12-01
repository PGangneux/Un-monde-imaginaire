#ifndef AFFICHAGE_HPP
#define AFFICHAGE_HPP

#include <vector>
#include "monde.hpp"

// La structure doit être ici : simulation.cpp l'utilise aussi
struct photo_ile
{
    std::vector<int> ages;
    std::vector<double> revenus;
};

std::vector<photo_ile> sauvegarder_niveau1(const struct monde *m);

void afficher_niveau1(const struct monde *m, const std::vector<photo_ile> &avant);

void afficher_niveau3(const struct monde *m, const float centres[3][3],
                      const float mins[3], const float maxs[3],
                      const std::vector<int> &groupes,
                      const std::vector<float> &ancienne_inflation);

#endif