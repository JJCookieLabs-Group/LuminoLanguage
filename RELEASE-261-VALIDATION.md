# Lumino 2.6.1 — validation des audits historiques

Source moteur figée : 394b6dc45960e02b3619a8e40fe33690dfcf289e.

La comparaison Windows/Linux sur cette révision a réussi 190 CTest et 281 exécutions complexes/stress par OS. La chaîne Windows de distribution s'est arrêtée sur les assertions des compteurs de registres de l'audit historique 2.5.10. La suite suivante (2.5.9) exigeait également l'ancien cache de slots sur des boucles maintenant exécutées par le moteur Generic adaptatif.

Les modifications portent uniquement sur les deux scripts de tests : aucun code moteur, aucune distribution et aucun changement de version.
- Résultats numériques originaux conservés : le calcul register_linear donne 425400. Les boucles doivent rester Generic et comptabiliser leurs instructions logiques si elles ne passent plus par l'ancien registre.
- Les contrôles spécifiques de registres des fonctions et de la récurrence flottante sont conservés.
- Ajout d'une boucle avec mutation de chaîne qui vérifie exactement 149 accès au cache et 2 défauts. La fixture de résolution paresseuse exerce réellement ce chemin : 0 accès pour la résolution temporaire, accès positifs lors d'un chargement persistant. Les autres contrôles de portée, d'alias et d'erreurs sont inchangés.
- Les assertions numériques de tous les microbenchmarks historiques sont conservées.

Vérification locale du binaire figé : execution2510.py 42/42, slots259.py 30/30 et toutes ses mesures, generic258.py et strings2511.py terminés, audit_lvm.py 30/30 avec `--require-optimized`. Nouvelle validation de la chaîne Windows nécessaire. La publication stable n'est pas encore effectuée.
