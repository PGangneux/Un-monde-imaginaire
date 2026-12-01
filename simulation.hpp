#ifndef SIMULATION_HPP
#define SIMULATION_HPP

#include <vector>
#include "monde.hpp"

float distance_euclidienne(const float v[3], const float centre[3]);

void calcul_centres(const struct monde *m, float centres[3][3],
                    const float mins[3], const float maxs[3],
                    const std::vector<int> &groupes);

void simulation(struct monde *local_monde, int pid, int nb_proc, int nb_year, int global_nb_iles);

#endif