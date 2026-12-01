"""Mesure un programme avec « perf stat » et trace les performances.

Dans --commande, {n} = nombre de processus, {fichier} = fichier monde.

Exemple (programme MPI) :
    python3 mesurer_perf.py --commande "mpirun -np {n} ./simulation {fichier}"
"""
import argparse
import csv
import os
import shlex
import shutil
import subprocess
import sys
import tempfile

FICHIERS = ["monde2.txt", "monde2.txt", "monde3.txt", "monde4.txt", "monde5.txt"]
PROCESSUS = [1, 2, 4, 6, 8, 12]


def lire_perf(texte):
    """Lit la sortie de perf (-x ';') : retourne (moyenne en s, variation en %)."""
    for ligne in texte.splitlines():
        champs = ligne.split(";")
        if len(champs) > 2 and champs[2].startswith("duration_time"):
            moyenne = float(champs[0]) / 1e9  # nanosecondes -> secondes
            variation = 0.0                   # absente s'il n'y a qu'un lancement
            if len(champs) > 3 and champs[3].endswith("%"):
                variation = float(champs[3].rstrip("%"))
            return moyenne, variation
    raise ValueError("temps introuvable dans la sortie de perf :\n" + texte)


def mesurer(commande, repetitions):
    # Un lancement d'essai : on s'arrête tout de suite si le programme échoue.
    essai = subprocess.run(commande, stdout=subprocess.DEVNULL,
                           stderr=subprocess.PIPE, text=True, errors="replace")
    if essai.returncode != 0:
        sys.exit(f"Le programme a échoué : {shlex.join(commande)}\n{essai.stderr}")

    with tempfile.TemporaryDirectory() as dossier:
        rapport = os.path.join(dossier, "perf.txt")
        perf = ["perf", "stat", "-r", str(repetitions), "-x", ";",
                "-e", "duration_time", "-o", rapport, "--"]
        resultat = subprocess.run(
            perf + commande, stdout=subprocess.DEVNULL,
            stderr=subprocess.PIPE, text=True, errors="replace",
            env={**os.environ, "LC_ALL": "C"})  # point comme séparateur décimal
        if resultat.returncode != 0:
            sys.exit(f"Erreur pendant la mesure :\n{resultat.stderr}")
        with open(rapport, encoding="utf-8") as f:
            return lire_perf(f.read())


def tracer(resultats, fichiers, processus, repetitions, sortie):
    import matplotlib
    matplotlib.use("Agg")  # fonctionne aussi sans écran
    import matplotlib.pyplot as plt

    fig, (g1, g2) = plt.subplots(1, 2, figsize=(13, 5))
    positions = range(len(processus))

    for fichier, marque in zip(fichiers, "os^dvP*X" * len(fichiers)):
        temps = [resultats[fichier, n][0] for n in processus]
        # perf donne la variation en % de la moyenne : on la convertit en secondes
        erreurs = [resultats[fichier, n][0] * resultats[fichier, n][1] / 100
                   for n in processus]
        nom = os.path.basename(fichier)
        g1.errorbar(positions, temps, yerr=erreurs, marker=marque,
                    capsize=4, label=nom)
        # accélération par rapport à la première valeur (1 processus)
        g2.plot(positions, [temps[0] / t for t in temps], marker=marque, label=nom)

    ref = processus[0]
    g2.plot(positions, [n / ref for n in processus], "k--", label="idéal")

    g1.set_title(f"Temps moyen ({repetitions} lancements)")
    g1.set_ylabel("Temps (secondes)")
    g1.set_ylim(bottom=0)
    g2.set_title(f"Accélération par rapport à {ref} processus")
    g2.set_ylabel(f"T({ref}) / T(n)")
    g2.set_ylim(bottom=0)
    for g in (g1, g2):
        g.set_xticks(list(positions), [str(n) for n in processus])
        g.set_xlabel("Nombre de processus")
        g.grid(alpha=0.3)
        g.legend()
    fig.tight_layout()
    fig.savefig(sortie, dpi=150)
    plt.close(fig)


def main():
    parser = argparse.ArgumentParser(description="Mesures de performance avec perf")
    parser.add_argument("--commande", required=True,
                        help='ex. : "mpirun -np {n} ./programme {fichier}"')
    parser.add_argument("-r", "--repetitions", type=int, default=50)
    parser.add_argument("--fichiers", nargs="+", default=FICHIERS)
    parser.add_argument("--processus", type=int, nargs="+", default=PROCESSUS)
    args = parser.parse_args()

    if "{n}" not in args.commande or "{fichier}" not in args.commande:
        parser.error("--commande doit contenir {n} et {fichier}")
    if args.repetitions < 1:
        parser.error("il faut au moins 1 répétition")
    if shutil.which("perf") is None:
        sys.exit("perf n'est pas installé sur cette machine.")
    absents = [f for f in args.fichiers if not os.path.isfile(f)]
    if absents:
        sys.exit("Fichiers introuvables : " + ", ".join(absents))
    try:  # vérifié avant les mesures, pour ne pas les perdre à la fin
        import matplotlib  # noqa: F401
    except ImportError:
        sys.exit("matplotlib manque : pip install matplotlib")

    resultats = {}
    with open("resultats.csv", "w", newline="", encoding="utf-8") as f:
        tableau = csv.writer(f)
        tableau.writerow(["fichier", "processus", "temps_moyen_s",
                          "variation_pct", "repetitions"])
        for fichier in args.fichiers:
            for n in args.processus:
                commande = [m.replace("{n}", str(n)).replace("{fichier}", fichier)
                            for m in shlex.split(args.commande)]
                print(f"{fichier}, {n} processus...", end=" ", flush=True)
                moyenne, variation = mesurer(commande, args.repetitions)
                resultats[fichier, n] = (moyenne, variation)
                print(f"{moyenne:.6f} s (± {variation:.2f} %)")
                tableau.writerow([fichier, n, f"{moyenne:.9f}",
                                  variation, args.repetitions])
                f.flush()  # les mesures déjà faites sont conservées

    tracer(resultats, args.fichiers, args.processus,
           args.repetitions, "performances.png")
    print("Créés : resultats.csv et performances.png")


if __name__ == "__main__":
    main()