# Lumino 2.6.1 — bilan final de développement des deux VM

**Statut :** version de test gelée, validation locale Linux achevée. Windows et WASM restent à valider sur cette révision. La branche main officielle 2.6.0 n'est pas modifiée.

## Duel classique (Linux)

Mêmes programmes, données, résultats et répétitions pour chaque moteur. Médianes de cinq paires d'essais, temps interne en millisecondes.

| Mode | Phase 6 | Phase 7 finale | Gain |
|---|---:|---:|---:|
| Generic VM | 729,96 | 689,28 | 1,06× |
| Typed VM | 4 405,39 | 4 334,53 | 1,02× |
| Optimized VM | 114,31 | 113,73 | 1,01× |

Les six résultats sont identiques. Les valeurs sont des mesures locales, pas une garantie générale de performance. La comparaison répétée (25 paires) entre la phase 4 et la phase 7 finale en Optimized VM donne **103,13 ms → 104,68 ms**, soit environ +1,5 % de temps, avec dispersion notable.

## Microbenchmarks classiques

Médianes de cinq paires, en ms, phase 7 finale :

| Test | Generic | Typed | Optimized |
|---|---:|---:|---:|
| while entier | 0,424 | 0,476 | 0,461 |
| for entier | 0,051 | 0,019 | 0,019 |
| Récurrence entière | 6,940 | 1,035 | 0,981 |
| Récurrence flottante | 20,538 | 1,225 | 1,310 |
| Conditions | 11,201 | 0,749 | 0,977 |
| Appels de fonctions | 44,521 | 0,901 | 0,963 |
| Appels imbriqués | 233,989 | 243,102 | 12,714 |
| Ajout à une liste | 43,275 | 0,782 | 0,781 |
| Indexation de liste | 23,959 | 0,972 | 0,910 |
| Dictionnaire : index | 29,642 | 1,074 | 1,183 |
| Dictionnaire : insertion | 22,073 | 1,636 | 1,720 |
| Copie foreach | 0,588 | 0,705 | 0,779 |
| Parcours Unicode | 0,076 | 0,116 | 0,115 |
| Méthodes de classe | 13,526 | 13,050 | 13,964 |
| Valeurs mixtes any | 144,950 | 125,401 | 131,168 |

## Contrôle complexe

| Test | Generic phase 6 | Generic phase 7 | Optimized phase 6 | Optimized phase 7 |
|---|---:|---:|---:|---:|
| Conditions composées | 12,549 | 13,021 | 2,331 | 2,233 |
| For imbriqués | 13,038 | 12,893 | 2,379 | 2,357 |
| While, break, continue | 13,315 | 13,261 | 3,204 | 2,709 |
| Triple imbrication | 17,004 | 20,264 | 3,297 | 3,143 |
| Court-circuit | 16,683 | 16,551 | 2,455 | 2,502 |
| Récurrence dépendante | 11,916 | 12,931 | 3,220 | 3,694 |
| Optimisation et fallback combinés | 10,238 | 9,130 | 13,719 | 2,394 |

Tous les résultats de contrôle sont vérifiés.

## Améliorations de la phase 7

- Méthodes simples de classe : réutilisation des chemins scalaires, sans modifier la sémantique des méthodes. Generic 33,993 → 13,526 ms ; Optimized 31,707 → 13,964 ms.
- Réutilisation des chemins Generic rapides par Optimized après refus des recettes spécialisées existantes. Parcours Unicode Optimized 3,345 → 0,115 ms.
- Sélection dynamique du moteur pour de longues boucles numériques admissibles. Le test mixte Optimized 13,719 → 2,394 ms conserve un véritable chemin de boucle optimisé.
- Sélection de rang dans certains pipelines locaux non échappants, sans changer le tri ordinaire ni les valeurs visibles.
- Les tests de diagnostic, de mutation, de repli et les compteurs VM restent disponibles.

## Tests de fiabilité locaux

- 231/231 exécutions complexes, 11 charges de travail, sept configurations, trois répétitions.
- 50/50 cas de stress, y compris isolation des workers, COW et canaux.
- 350 assertions aléatoires dans les quatre modes testés ; 253 assertions de contrat.
- 720 vérifications différentielles indépendantes dans les quatre modes.
- 201/201 exécutions extrêmes (67 programmes), 1 122 assertions de correction.
- 12 cas de diagnostic/mutation dans quatre modes, six cas d'erreurs additionnels ; tests ciblés phases 5, 6 et 7 réussis.

## Limites et décision de gel

Le duel Optimized reste proche de son niveau antérieur sur la mesure répétée, mais certaines charges sont moins rapides. En particulier, les appels imbriqués Generic ont augmenté de 140,109 à 208,425 ms entre phase 4 et phase 7 (15 paires). Les boucles triple-imbrication et certaines charges mixtes ont également régressé dans la comparaison phase 6 → 7. Le résultat ne signifie donc pas que chaque programme est plus rapide.

Les optimisations sont gelées à la demande du créateur. Ce document ne constitue pas une annonce de release stable : la validation Windows et WebAssembly sur la révision finale reste nécessaire.
