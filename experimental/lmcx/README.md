# LMCX 0.3 — lecteur/assembleur LMC2 expérimental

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

L'extension par défaut de compilation est maintenant **.lmc**. Pour utiliser le
format expérimental : `VM.exe --compile-x file.lma` (ou choisir une sortie .lmcx).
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
- bytecode.hpp / vm.hpp : format et machine LMCX étendus à 45 opcodes.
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

## LMCX 0.3 — les 45 identifiants sont exécutables en mode expérimental

Les 15 anciens opcodes réservés deviennent utilisables. Il s'agit de
**conventions d'assemblage LMCX**, pas d'une réimplémentation exacte de
l'ensemble de la sémantique Lumino. Les opcodes gardent leurs numéros.
Les anciens fichiers .lmcx restent lisibles ; les nouveaux opcodes ne
fonctionnent pas sur une VM antérieure. Le format LMC2 officiel et son
sous-ensemble de lecture/écriture ne sont pas modifiés.

| Instruction | Opérandes | Effet expérimental |
|---|---|---|
| SELECT | module.membre n | Appelle le membre avec n arguments ; n=0 permet de lire un champ de dictionnaire/module |
| CLOSURE | label n | Empile une fonction à n arguments, captures locales par copie |
| DEFINE | nom label n | Lie une fonction à n arguments dans le frame courant |
| MULTI | nom1 nom2 ... | Dépile les valeurs et affecte dans l'ordre |
| ENUM | nom membre1 membre2 ... | Crée un dictionnaire de membres numérotés depuis 0 |
| IF_BLOCK | fin | Dépile condition, saute à fin si fausse |
| WHILE | fin | Dépile condition, saute à fin si fausse |
| FOR | fin | Dépile condition, saute à fin si fausse ; mise à jour et saut explicites |
| EACH | nom fin | Au premier passage dépile une collection, puis affecte le prochain élément ; saute à fin après épuisement |
| SWITCH | défaut valeur1 label1 ... | Dépile valeur, saute au premier cas égal ou au défaut |
| TRY | catch fin | Intercepte une exception jusqu'au début du catch, restaure la pile et empile son message ; saut explicite vers fin en chemin normal |
| WEB_BLOCK | fin | Dépile le nom d'une balise HTML, écrit son ouverture et la ferme en quittant le bloc ; pas d'ABI lumWebsite |
| COMPOUND_NAME | nom opérateur | Dépile RHS et modifie la variable par opération binaire |
| COMPOUND_ATTR_NAME | objet attribut opérateur | Dépile RHS et modifie le champ d'un dictionnaire |
| LOAD_MEMBERS | module nom1 nom2 ... | Lie des valeurs/fonctions exportées au frame courant |

WHILE et FOR sont des tests de boucle à plat : le code calcule la condition
avant l'instruction, construit son corps, puis JUMP vers le label qui
recalcule cette condition. Ce ne sont pas les sous-programmes WHILE/FOR de
LMC2. EACH itère sur un instantané de la collection ; les dictionnaires
fournissent les clés, les chaînes des octets. Les fonctions utilisent
LOAD_LOCAL index et SIGNAL return / return_void ; CALL nom n ou CALL TOP n
appelle une fonction définie. Les captures sont des copies, pas des
références lexicales mutables. Les classes, signaux structurés
break/continue, finally, exceptions typées et objets Web officiels ne sont
pas reproduits. Pour les boucles et branches de LMCX, utiliser JUMP.

### Modules locaux

Créer util.lma :

```asm
DEFINE add fn 2
HALT
fn:
    LOAD_LOCAL 0
    LOAD_LOCAL 1
    BINARY +
    SIGNAL return
```

Dans un autre fichier du même dossier :

```asm
IMPORT "util.lma"
CONST 20
CONST 22
CALL util.add 2
CALL println 1
HALT
```

Résultat : 42. On peut aussi écrire LOAD_MEMBERS util add puis CALL add 2.
IMPORT "util" cherche util.lma avant util.lmcx. Les chemins relatifs sont
résolus par rapport au fichier qui importe. L'alias est le nom du fichier
sans extension. Les modules sont initialisés une fois par chemin et par VM ;
les variables du module deviennent des exports (copies). Les imports
circulaires et les conflits d'alias sont refusés. Les fonctions exportées
gardent leur propre programme et leurs captures. Les alias de modules sont
partagés par la VM, pas isolés lexicalement. Les modules .lmcx sont
compilés avec --compile-x ; .lmc officiel, DLL et paquets ABI ne sont
pas pris en charge par cet importateur.

Modules natifs **partiels** :
- Console : print, println, input, input_int, readln.
- math : sqrt, sin, cos, tan, abs, pow, log, exp, floor, ceil.
- random : random, randint, seed, uniform, choice (listes).
- time : time, start, end, sleep, wait, date, datetime (secondes).
Les appels à effet sans résultat (affichage, init, seed, attente) ne
poussent rien dans le dialecte LMCX. Ce ne sont pas les bibliothèques
standard complètes, ni une interface vers des DLL Lumino.

### Tests 0.3

```sh
python3 test.py ./VM
python3 test_lmc2.py ./VM
python3 test_import_loop.py ./VM
python3 test_all_opcodes.py ./VM
```

89 contrôles locaux réussis sous Linux (40 + 24 + 11 + 14).
test_all_opcodes.py teste les 15 nouveaux opcodes, le binaire LMCX, les
modules source/bytecode, les fonctions exportées, les cycles et erreurs.
La compilation Windows et une nouvelle comparaison avec le runtime
officiel ne sont pas vérifiées sur cette version.
