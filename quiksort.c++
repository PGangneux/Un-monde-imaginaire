#include <iostream>
#include <omp.h>
#include <cstdlib>
#include <ctime>

using namespace std;


// void QuickSort(int* A, int q, int r) {
//     if (q<r) {
//         int x = A[q];
//         int s = q;
//         for (int i=q+1; i<r; i++) {
//             if (A[i]<=x) {
//                 s++;
//                 swap(A+s,A+i);
//             }
//         }
//         swap(A+q,A+s);
//         QuickSort(A,q,s);
//         QuickSort(A,s+1,r);
//     }
// }

void Partitionnement_seq(int* tab, int n, int pivot, int* s, int* r) {
    *s = 0;
    *r = 0;

    for (int i = 0; i < n; i++) {
        if (tab[i] <= pivot) {
            (*s)++;
        } else {
            (*r)++;
        }
    }
}



void Partitionnement(int* tab, int n, int pivot, int nb_threads, int* s, int* r){
    int nb_parts = n/nb_threads;
    int nb_elems = n/nb_parts; 
    
    #pragma omp parallel num_threads(nb_threads)
    {
        int id = omp_get_thread_num();
        int start = id * nb_parts; 
        int end;

        if (id == nb_threads - 1)
            end = n;
        else
            end = start + nb_parts;



        int* sub_tab = tab + start;
        Partitionnement_seq(sub_tab, end-start, pivot, &s[id], &r[id]);

    }
};




void SommePrefixe(int* s, int* r, int* somme_left, int* somme_right, int nb_threads){
    somme_left[id] = 0;
    somme_right[id] = 0;
    
    for (int id = 0; id<nb_threads; id++){
        somme_left[id+1] = somme_left[id] + s[id];
        somme_right[id+1] = somme_right[id] + r[id];
    }
}


void Rearrangement(int* somme_left, int* somme_right,
                   int* tab, int* res, int n, int nb_threads) {

    int nb_parts = n / nb_threads;

    int total_left = somme_left[nb_threads];

    #pragma omp parallel num_threads(nb_threads)
    {
        int id = omp_get_thread_num();

        int start = id * nb_parts;
        int end;

        if (id == nb_threads - 1)
            end = n;
        else
            end = start + nb_parts;

        int pos_left = somme_left[id];
        int pos_right = total_left + somme_right[id];

        for (int i = start; i < end; i++) {

            if (tab[i] <= pivot) { 
                res[pos_left] = tab[i];
                pos_left++;
            }
            else {
                res[pos_right] = tab[i];
                pos_right++;
            }
        }
    }
}









int main(int argc, char** argv) {

    if (argc<2) {
        cout << "Mauvaise utilisation du programme :" << endl;
        cout << "./Tri [taille du tableau] " << endl;
        return 1;
    }

    int n = atoi(argv[1]);

    int* tab = new int[n];

    srand(time(NULL));
    for (int i=0; i<n; i++)
        tab[i] = rand()%100;

    int* s = new int[4];
    int* r = new int[4];
    Partitionnement(tab,n,tab[0],4,s,r);

    cout << pivot << 
    for (int i=0; i<n; i++)
        cout << tab[i] << " ";
    cout << endl;
    return 0;
}