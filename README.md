# Un monde imaginaire

## Présentation du projet

Soit un monde imaginaire composé d’un ensemble d’ìles partiellement connectées par des ponts. Ce monde est habité par des individus caractérisés par un nom, un âge et un revenu mensuel.

L’objectif du projet est de modéliser ce monde et de le faire évoluer à partir de différentes règles qui vont s’appliquer au fil du temps.

Cette évolution va être itérative où une itération représente une année de vie dans ce monde. Ainsi avant de passer à l’itération suivante il faut faire sa mise à jour selon toutes les règles d’évolution

## Prérequis

Pour compiler et exécuter le programme, il faut disposer de :

- Un compilateur C++ compatible avec C++11 ;
- OpenMPI (`mpicxx` et `mpirun`) ;
- Make ;
- Valgrind (facultatif, pour vérifier la gestion mémoire).

## Compilation

Pour compiler le projet, exécuter :

```bash
make
```

Cette commande compile les fichiers sources :
- `main.c++`
- `monde.c++`
- `simulation.c++`
- `affichage.c++`

Elle génère ensuite l'exécutable `simulation`.

## Lancer la simulation

Le lancement peut se faire directement avec MPI :

```bash
mpirun -np 4 ./simulation monde1.txt 0
```

Les arguments sont les suivants :

- `-np 4` : nombre de processus MPI utilisés ;
- `monde1.txt` : fichier contenant les données du monde ;
- `0` : rang du processus ROOT.

### Utilisation avec Makefile

Le Makefile permet également de lancer directement la simulation :

```bash
make run
```

Par défaut, les paramètres sont :
- Nombre de processus : `4` ;
- Fichier d'entrée : `monde1.txt` ;
- Rang ROOT : `0`.

Il est possible de modifier ces paramètres :

```bash
make run NP=5 ROOT=1
```

Cette commande lance la simulation avec 5 processus MPI et le processus de rang 1 comme ROOT.

## Vérification de la mémoire avec Valgrind

Pour lancer la simulation avec Valgrind :

```bash
make valgrind
```

Cette commande permet notamment de détecter :
- Les fuites mémoire ;
- Les blocs mémoire encore accessibles ou perdus ;
- Les erreurs liées à l'utilisation de la mémoire.

Un fichier de log distinct est créé pour chaque processus MPI, sous la forme :

```text
valgrind.<pid>.log
```

Il est également possible de modifier le nombre de processus et le rang ROOT :

```bash
make valgrind NP=5 ROOT=1
```

## Nettoyage

Pour supprimer les fichiers objets, l'exécutable et les fichiers de logs Valgrind :

```bash
make clean
```

Pour nettoyer puis recompiler entièrement le projet :

```bash
make rebuild
```