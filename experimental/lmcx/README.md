# LMCX 0.2.1 — lecteur/assembleur LMC2 expérimental

VM indépendante en C++17, sans LLVM, JIT, DLL ni runtime Lumino requis.
Elle reprend la partie du format binaire officiel LMC2 de Lumino 2.6.3-dev2
nécessaire aux instructions prises en charge. **Ce n'est pas encore une VM
Lumino complète et elle ne peut pas exécuter tous les fichiers officiels.**
Les fichiers LMC2 générés sur les exemples ont été acceptés par Lumino.

## Construire sous Windows (MSYS2 UCRT64)

```powershell
g++ Main.cpp -std=c++17 -O3 -Wall -Wextra -o VM.exe
.\VM.exe --compile examples\hello.lma
.\VM.exe examples\hello.lmc
.\VM.exe --disassemble examples\hello.lmc
.\VM.exe --verify examples\hello.lmc
```

Le fichier de sortie ne doit pas déjà exister. On peut aussi indiquer un chemin
de sortie : `VM.exe --compile file.lma file.lmc`.

L'extension par défaut de compilation est maintenant **.lmc**. Pour garder le
format 0.1 : `VM.exe --compile-x file.lma` (ou choisir une sortie .lmcx).
Un fichier .lma exécuté directement utilise toujours la VM LMCX, même avec
IMPORT : les sauts arrière restent possibles. `--run-lmc file.lma` force le
mode officiel pour que son comportement corresponde au fichier .lmc compilé.
Les deux formats sont identifiés par leurs octets d'en-tête.

## Exemple

```asm
IMPORT "math"
CONST 25
CALL math.sqrt 1
CALL println 1
HALT
```

Résultat : 5 (ou 5.0 en mode LMC2). Les appels `print` et `println` sont des raccourcis vers
Console. IMPORT math/Console charge et initialise le module. Dans le
véritable LMC2 cette initialisation est représentée par un CALL distinct.
Le CALL d'assembleur abaisse les arguments sur la pile en déclarations
temporaires et sous-programmes d'arguments comme le codec officiel le prévoit.
Le CALL canonique renvoie toujours une valeur (VOID pour println) et le
raccourci Console génère un POP. STORE TOP conserve la valeur via LOAD,
alors que STORE canonique dépile. DICT n compte les paires dans le dialecte
LMA, les opérandes dans le binaire officiel.

## Architecture

- Main.cpp : lexer, assembleur simple, CLI.
- opcodes.hpp : valeurs numériques officielles des 45 opcodes.
- value.hpp : valeurs et calculs du prototype.
- bytecode.hpp / vm.hpp : format et machine LMCX 0.1, conservés.
- lmc2.hpp : codec LMC2, abaissement LMA, vérification de la pile, machine canonique.
- fixtures/ : deux fichiers LMC2 réellement produits par le compilateur Lumino,
  accompagnés de leur source .lmno.

## Format binaire

En-tête officiel de 24 octets :
- 8 octets : 4C 4D 43 00 4C 56 4D 0A (LMC NUL LVM LF)
- uint32 LE : 2 (version)
- uint32 LE : 0 (syntaxe moderne)
- uint32 LE : taille du payload
- uint32 LE : CRC32 du payload

Payload : table de chaînes, table de constantes, programmes imbriqués ;
varints non signés, zigzag pour int64, flottants IEEE754, masques de champs
et opcode d'un octet. Le code est fondé sur lmc.hpp, lmc_compact.hpp et
lvm_bytecode.hpp de la branche de développement 2.6.3-dev2.

## Limites importantes

Le format est celui du projet Lumino, mais seules certaines constructions
canoniques sont acceptées : CONST (int64, float64, bool, chaîne, VOID),
LOAD, DECLARE, STORE, COMPOUND_NAME, UNARY, BINARY, TRUTH, POP, FORMAT,
LIST, TUPLE, DICT, SET, GET_INDEX, JUMP/JUMP_TRUE/JUMP_FALSE vers l'avant,
NOP, SPECIAL, IMPORT Console/math, CALL membre simple, WHILE canonique.
Les sous-programmes WHILE provenant du compilateur officiel sont lisibles.
L'assembleur LMA ne génère pas encore ces blocs : pour ses boucles avec
sauts arrière, continuer d'utiliser --compile-x. Les labels de saut
vers l'avant sont remappés aux indices canoniques.

Le mode LMC2 ne prend pas encore en charge LMC1, syntaxe legacy, BigInt,
UNSET, DEFINE/CLOSURE, fonctions définies par l'utilisateur, callbacks,
import arbitraire de modules .lmc, autres modules natifs, opérations
mutables et autres blocs structurés. Les types ne sont pas contrôlés avec
la même rigueur que dans Lumino, les valeurs sont copiées, les chaînes sont
indexées par octet ; même sur les opcodes pris en charge les sémantiques
numériques et de collection ne sont pas toutes identiques. Les modules
Console/math sont des implémentations locales partielles ; math comprend
sqrt, sin, cos, abs. Un opcode ou une structure non pris en charge est
rejeté, pas silencieusement assimilé à un NOP. Ce n'est pas un sandbox.
Exécuter uniquement des fichiers de confiance.

## Vérification Linux

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic Main.cpp -o VM
python3 test.py ./VM
python3 test_lmc2.py ./VM
# Test croisé facultatif avec l'exécutable officiel 2.6.3-dev2 :
python3 test_lmc2.py ./VM /chemin/lumino
```

40 contrôles de régression LMCX + 34 contrôles LMC2 (avec référence) réussis.
Le runtime de référence était un binaire Linux 2.6.3-dev2 existant, utilisé
dans une copie de test dont la dépendance ABI de remainder@GLIBC_2.43 a été
ajustée vers GLIBC_2.2.5 pour le système de test ; aucune modification du
codec ni du runtime source. Les programmes de test n'utilisent pas remainder.
Le runtime officiel a vérifié puis exécuté les fichiers hello, types et math
créés par l'assembleur ; la VM locale a exécuté hello et loop compilés par
Lumino. Le runtime de référence n'est pas inclus dans le ZIP.
La compilation Windows n'a pas été vérifiée.

## LMCX 0.2.1 : imports et boucles

Le mode LMCX (exécution directe .lma ou compilation --compile-x) accepte
IMPORT "Console", IMPORT "math", IMPORT "random" ainsi que les sauts arrière.
Le mode officiel LMC2 reste inchangé et strict : les nouveaux appels
random et input ne sont pas pris en charge dans son sous-ensemble.

- CALL random.randint 2 : bornes entières inclusives.
- CALL random.random 0 : nombre flottant dans [0,1).
- CALL math.sqrt/sin/cos/abs 1.
- CALL input 0/1 ou Console.input/readln : lit une ligne (argument facultatif
  = invite). CALL input_int 0/1 : lit un entier. CALL int 1 : convertit une
  chaîne entière. Les entrées invalides/EOF provoquent une erreur.
- CALL Console.print/println n, après IMPORT "Console". Les fonctions
  d'affichage, IMPORT et l'alias .init n'empilent aucun résultat.

Voir examples/guess.lma ; la version .lmcx est produite avec --compile-x.
Ce n'est pas le format officiel .lmc. En cas de saut conditionnel,
JUMP_TRUE/JUMP_FALSE lisent le sommet sans le dépiler ; prévoir POP.
