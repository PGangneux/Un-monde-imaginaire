"""Génère un fichier décrivant des îles et les ponts qui les relient.

Exemples :
    python generer_tests.py 500
    python generer_tests.py 500 --ponts 800 --sortie monde.txt
"""
import argparse
import random
import string

MAX_ILES = 10000


def generer_noms(nb):
    """Retourne nb noms différents de 3 lettres minuscules."""
    noms = set()
    liste = []
    while len(liste) < nb:
        nom = "".join(random.choices(string.ascii_lowercase, k=3))
        if nom not in noms:
            noms.add(nom)
            liste.append(nom)
    return liste


def generer_ponts(nb_iles, nb_ponts):
    """Retourne des ponts distincts (a, b), avec a < b, triés."""
    ponts = set()
    while len(ponts) < nb_ponts:
        a, b = random.sample(range(nb_iles), 2)  # deux îles différentes
        ponts.add((min(a, b), max(a, b)))        # évite le doublon b-a
    return sorted(ponts)


def ecrire_fichier(chemin, nb_iles, nb_ponts):
    noms = generer_noms(nb_iles)
    ponts = generer_ponts(nb_iles, nb_ponts)

    with open(chemin, "w", encoding="utf-8") as f:
        f.write(f"{nb_iles}\n")
        for numero, nom in enumerate(noms):
            habitants = random.randrange(50, 1001, 5)  # 50 à 1000, pas de 5
            f.write(f"{numero} {nom} {habitants}\n")
        f.write(f"{len(ponts)}\n")
        for a, b in ponts:
            f.write(f"{a} {b}\n")


def main():
    parser = argparse.ArgumentParser(description="Générateur d'îles et de ponts")
    parser.add_argument("iles", type=int, nargs="?",
                        help=f"nombre d'îles (1 à {MAX_ILES})")
    parser.add_argument("--ponts", type=int,
                        help="nombre de ponts (par défaut : environ 1,1 par île)")
    parser.add_argument("--sortie", help="nom du fichier créé")
    args = parser.parse_args()

    nb_iles = args.iles
    if nb_iles is None:  # lancé sans argument : on pose la question
        try:
            nb_iles = int(input(f"Nombre d'îles (1 à {MAX_ILES}) : "))
        except ValueError:
            parser.error("il faut saisir un nombre entier")

    if not 1 <= nb_iles <= MAX_ILES:
        parser.error(f"le nombre d'îles doit être entre 1 et {MAX_ILES}")

    max_ponts = nb_iles * (nb_iles - 1) // 2
    if args.ponts is None:
        nb_ponts = min(round(nb_iles * 1.1), max_ponts)
    else:
        nb_ponts = args.ponts
    if not 0 <= nb_ponts <= max_ponts:
        parser.error(f"le nombre de ponts doit être entre 0 et {max_ponts}")

    chemin = args.sortie or f"iles_{nb_iles}.txt"
    ecrire_fichier(chemin, nb_iles, nb_ponts)
    print(f"Fichier créé : {chemin} ({nb_iles} îles, {nb_ponts} ponts)")


if __name__ == "__main__":
    main()