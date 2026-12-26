> 2.5.0-rc1: C++23 runtime, based on the 2.4.56 language. Historical version labels below describe the original documentation. Rebuild native extensions with the matching beta SDK and compiler.

# Guide de programmation — Lumino 2.4.51

**Guide en français, fondé sur la branche `native-2.4.51-lvm`.** Il décrit la syntaxe disponible dans le moteur natif et la génération VS Code 2.4.51. Le moteur et l'extension n'emploient pas toujours le même numéro de version dans les anciens fichiers ; vérifie `lumino --version` pour ton exécutable.

**[Playground exécutable en ligne](https://jjcookielabs.github.io/index.html)** · [Code source](https://github.com/JJCookieLabs-Group/LuminoLanguage/tree/native-2.4.51-lvm) · [Extension VS Code](https://marketplace.visualstudio.com/items?itemName=jjcookielabs.lumino-syntax)

## Sommaire

1. Installation et exécution
2. Premier programme
3. Syntaxe, commentaires et affichage
4. Variables et types
5. Opérateurs
6. Conditions et boucles
7. Fonctions et tuples
8. Collections et chaînes
9. Modules et imports
10. Fichiers et OS
11. Classes et erreurs
12. rescon : ressources
13. LuminoVM et LVS
14. LPM et lumWebsite
15. Exercices, playground et limites

## 1. Installer et lancer Lumino

Pour essayer sans installation, ouvre le playground, sélectionne **2.4.51 · C++ / WASM**, puis clique sur Run. Le moteur navigateur est une compilation du C++ ; les fichiers sont virtuels, les DLL/SO externes et les commandes système ne sont pas disponibles. Les mesures de RAM physique de rescon ne sont pas accessibles.

Pour installer localement, récupère la branche :

~~~bash
git clone --branch native-2.4.51-lvm https://github.com/JJCookieLabs-Group/LuminoLanguage.git
cd LuminoLanguage
~~~

Sur Windows, compile le moteur depuis la racine du dépôt avec `.\compile.bat` (outils MSYS2 UCRT64 et Boost requis). Puis :

~~~powershell
.\dist\lumino.exe --version
.\dist\lumino.exe examples\test.lmno
.\dist\lumino.exe
~~~

Avec un binaire installé dans ton `PATH` :

~~~powershell
lumino main.lmno
lumino check main.lmno
lumino --benchmark
~~~

Sous Linux, le projet prévoit CMake, un compilateur C++17 et `ctest`. Consulte [README](README.md) et [NATIVE](NATIVE.md). Aucun interpréteur Python n'est requis pour **exécuter** Lumino ; certains outils de développement/tests peuvent utiliser Python.

## 2. Hello World

Crée `hello.lmno` :

~~~lmno
addm //lumlan//
lumlan.init()
lumlan.cprint("Hello World!\n")
~~~

`cprint` n'ajoute pas automatiquement de saut de ligne. `addm` déclare un module, `init()` rend ses membres disponibles de manière persistante.

## 3. Syntaxe, commentaires et affichage

Les commentaires sont entourés de `^`. Les blocs utilisent `:{ ... }`. Le point-virgule peut séparer des instructions.

~~~lmno
^ Ceci est un commentaire. ^
addm //lumlan//
lumlan.init()
var message:(string)="Lumino"
lumlan.cprint("Bonjour \f{message} !\n")
lumlan.cprint("2 + 3 = \f{2+3}\n")
~~~

`\f{expression}` insère une expression dans une chaîne. Les chaînes et chemins du code doivent respecter les règles d'échappement.

## 4. Variables et types

~~~lmno
var age:(int)=12
var pi:(float)=3.14
var ok:(bool)=TRUE
var title:(const string)="Lumino"
var temporary(tmp int)=7
var dynamic:(any)=FALSE
var inferred=42
var huge:(int)=2**1000
~~~

Types usuels : `int` (précision arbitraire), `float`, `bool`, `string` / `str`, `char`, `byte`, `bytes`, `lst`, `tuple`, `dct`, `set`, `complex`, `any` et `void`. Constantes spéciales : `TRUE`, `FALSE`, `VOID`. Les modificateurs incluent `const`, `tmp` et `global`. `list` et `long` ne sont pas des types de déclaration.

## 5. Opérateurs

| Usage | Symboles |
| --- | --- |
| Calcul | `+ - * / /% % **` |
| Comparaison | `== != < <= > >=` |
| Logique | `AND OR NOT`, `!` |
| Bits | `BAND BOR XOR BNOT LSHIFT RSHIFT` |
| Affectation | `= += -=` et incréments (`++` / `--`) |

`/%` réalise la division entière ; `/` représente la division normale.

~~~lmno
var n:(int)=10
n++
var remainder:(int)=n%3
var mask:(int)=5 XOR 3
~~~

## 6. Conditions et boucles

~~~lmno
addm //lumlan//
lumlan.init()
var score:(int)=75
if (score>=90):{
    lumlan.cprint("Excellent\n")
}else (if (score>=50)):{
    lumlan.cprint("Bravo\n")
}else():{
    lumlan.cprint("Essaie encore\n")
}
for (i:(int)=0,i<3,i++):{
    lumlan.cprint(i,"\n")
}
var k:(int)=0
while (k<3):{
    k++
}
~~~

Pour sortir d'une boucle ciblée : `break:<"while">` ou `break:<"for">`. `continue` propose aussi un contrôle ciblé. Des formes `switch/case/default` existent.

## 7. Fonctions et tuples

**Attention : les appels de fonctions nommées utilisent un tuple**, et non la liste `[ ... ]` des premières versions :

~~~lmno
addm //lumlan//
lumlan.init()
lumlan.defin("sum",(x:(int),y:(int)),int):{
    return x+y
}
var result:(int)=function("sum",(2,3))
lumlan.cprint(result,"\n")
~~~

| Expression | Signification |
| --- | --- |
| `()` | Tuple vide |
| `(5,)` | Tuple à un seul élément |
| `(2,3)` | Tuple de deux éléments |
| `(5)` | Expression entre parenthèses, **pas** tuple |

Une fonction sans résultat peut déclarer `VOID`, et la récursion, les valeurs par défaut et `lambda` sont prévues dans le langage.

## 8. Collections et chaînes

~~~lmno
var numbers:(lst)=[3,1,2]
numbers.sort()
numbers.append(4)
var pair:(tuple)=(10,20)
var data:(dct)={"language":"Lumino"}
var unique:(set)="{1,2}".set()
var name:(string)="  Lumino  "
~~~

Le module intégré `smanip` rend les manipulations explicites :

~~~lmno
addm //smanip//
smanip.init()
var cleaned:(string)=name.smanip.trim().smanip.upper()
var number:(int)="42".int()
~~~

Certaines conversions existent également en méthodes directes sur les chaînes, par exemple `"42".int()` et `'{"x":1}'.dict()`. Ces conversions analysent des données et n'exécutent pas du code. Pour les limites Unicode et toutes les fonctions, lis [SMANIP.md](docs/packages/SMANIP.md).

## 9. Modules et imports

~~~lmno
addm //math// as //m//
var root:(float)=from #m# use {function("sqrt",(25,))}
m.init()
var pi:(float)=m.pi
~~~

`addm` enregistre ; `.init()` charge l'interface publique et conserve son état ; `from #module# use {...}` permet un usage sélectif. Modules natifs de base : `lumlan`, `math`, `random`, `time`, `filemgr`, `OS`, `smanip` et `rescon`. `lumWebsite` est un **module natif externe**, à installer séparément dans une version compatible.

## 10. Fichiers et système

~~~lmno
addm //filemgr//
filemgr.init()
filemgr.write("note.txt","Bonjour Lumino\n")
var note:(string)=filemgr.read("note.txt")
~~~

Le module `filemgr` expose 34 opérations, dont `read`, `write`, `append`, `copy`, `move`, `mkdir`, `listdir` et `glob`. **Attention : `write` écrase un fichier existant.**

~~~lmno
addm //OS//
var here:(string)=OS.getcwd()
var path:(string)=OS.path.join(here,"note.txt")
~~~

`OS` s'initialise automatiquement avec `addm`. `OS.system()` lance des commandes shell avec les permissions de l'utilisateur : n'y passe jamais une entrée non fiable.

## 11. Classes et gestion des erreurs

~~~lmno
addm //lumlan//
lumlan.init()
lumlan.class(name:(string)="Counter"):{
    var value:(int)=0
    lumlan.defin("init",(start:(int)),VOID):{
        self.value=start
    }
    lumlan.defin("increment",(),VOID):{
        self.value++
    }
}
var counter:(Counter)=Counter(10)
counter.increment()
~~~

Les classes prennent en charge méthodes et héritage simple. Pour traiter une erreur :

~~~lmno
try:{
    raise("erreur de demonstration")
}except ():{
    lumlan.cprint("Erreur interceptee\n")
}finally:{
    lumlan.cprint("Fin\n")
}
~~~

## 12. rescon — Resource Control

Le module intégré `rescon` **observe** les ressources. L'exemple suivant est destiné au moteur desktop ; dans le navigateur, utilise plutôt `rescon.elapsed()` ou les compteurs LVM :

~~~lmno
addm //lumlan//
addm //rescon//
lumlan.init()
rescon.init()
lumlan.cprint(rescon.report(),"\n")
lumlan.cprint(rescon.memory(),"\n")
lumlan.cprint(rescon.lvm_instructions(),"\n")
~~~

Fonctions documentées : `memory()`, `memory_peak()`, `memory_total()`, `memory_available()` (octets), `elapsed()`, `cpu_time()` (secondes), `cpu()`, `report()`, `modules()`, `is_loaded(name)`, `is_initialized(name)` et compteurs LVM.

**Non implémenté dans cette branche :** `rescon.limit_memory()`, `rescon.limit_time()`, `rescon.collect()`, `rescon.unload()` et `rescon.block`. Ce sont des idées de fonctionnalités futures, pas des commandes à utiliser ! Voir [RESCON.md](docs/packages/RESCON.md).

## 13. LVM et LVS : comprendre le moteur

Le parseur convertit le code en représentation syntaxique, puis un compilateur produit du bytecode exécuté par **LuminoVM**. La voie générale utilise une pile ; les boucles compatibles peuvent bénéficier d'une spécialisation typée. Le **Lumino Value System** fournit des objets de valeur par type et la promotion des entiers en précision arbitraire.

~~~text
Source .lmno
    ↓
Lexeur / parseur
    ↓
Compilation
    ↓
Bytecode LVM → exécution
              ↘ boucles compatibles : spécialisation typée
~~~

Ce n'est pas du JIT. `LUMINO_VM=0` choisit le bytecode générique, **pas** un interpréteur AST.

~~~powershell
.\dist\lumino.exe --lvm-opcodes
.\dist\lumino.exe --lvm-disassemble examples\test.lmno
~~~

Les options disponibles peuvent dépendre de l'exécutable compilé. Voir [LVS.md](LVS.md) et [CHANGELOG.md](CHANGELOG.md).

## 14. LPM et lumWebsite

`lpm` est un programme distinct fourni dans les distributions compatibles :

~~~text
lpm search
lpm install NOM_DU_PAQUET
lpm list
lpm verify
lpm init monModule
~~~

Les paquets source (`lmpkg-1`) et natifs (`lmpkg-2`) suivent des règles différentes. Le format natif DLL/SO nécessite un **ABI v5** et une toolchain compatibles avec ce moteur. Ne charge pas de binaires inconnus.

Le module `lumWebsite` doit être **installé séparément** via un paquet natif compatible. Il propose génération HTML, serveur HTTP local et callbacks natifs dans le serveur de développement. L'HTML exporté seul est statique. Voir [WEBSITE.md](docs/packages/WEBSITE.md) et [API.md](docs/packages/API.md).

## 15. Exercice : deviner un nombre

~~~lmno
addm //lumlan//
addm //random//
lumlan.init()
random.init()
var answer:(int)=from #random# use {function("randint",(0,100))}
var guess:(int)=-1
var attempts:(int)=0
while (guess!=answer):{
    lumlan.cprint("Guess: ")
    lumlan.cscan(guess)
    attempts++
    if (guess<answer):{
        lumlan.cprint("Too low!\n")
    }else (if (guess>answer)):{
        lumlan.cprint("Too high!\n")
    }else():{
        lumlan.cprint("Correct!\n")
    }
}
lumlan.cprint("Attempts: \f{attempts}\n")
~~~

Enregistre le jeu sous `guess.lmno`, puis lance-le avec le **moteur natif**. Le [playground public](https://jjcookielabs.github.io/index.html) dispose d'un moteur WebAssembly 2.4.51 publié. Sélectionne cette version et renseigne les entrées dans stdin avant Run. Le dossier [playground/](playground/) de ce dépôt reste un éditeur statique distinct.

## À retenir

Lumino 2.4.51 est **en développement**. Les tests documentés d'autres versions ne garantissent pas la réussite de la compilation actuelle. Les modules natifs ne sont pas sandboxés ; `rescon` ne fixe pas de quotas stricts ; le serveur `lumWebsite` n'est pas destiné à la production.

Les exemples pédagogiques de cette édition n'ont pas été exécutés individuellement.

Sources : [LANGUAGE.md](LANGUAGE.md), [LVS.md](LVS.md), [RESCON.md](docs/packages/RESCON.md), [NATIVE.md](NATIVE.md), [LPM.md](LPM.md) et le dossier [examples/](examples/).
