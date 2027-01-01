# Guide de programmation — Lumino 2.5.0

**Édition française — Lumino 2.5.0 Stable, moteur natif C++23 (RC5 HPE).**

Lumino est un langage typé à modules explicites, exécuté par LuminoVM (LumVM), avec Lumino Value System (LVS) pour ses valeurs. Il fonctionne sans interpréteur Python. Ce guide concerne le moteur desktop Windows/Linux et l'extension VS Code 2.5.0 ; les anciennes syntaxes peuvent être incompatibles.

[Code source 2.5.0](https://github.com/JJCookieLabs-Group/LuminoLanguage/tree/native-2.5.0) · [Référence du langage](LANGUAGE.md) · [Registre LPM](https://github.com/LuminoLanguage/LuminoPackageRegistry) · [Ancien guide 2.4.51](Guide-Lumino-2.4.51.md)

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
14. LPM, packages externes et ResSys
15. Exercice interactif
16. Limites et bonnes pratiques

## 1. Installer et lancer Lumino

Récupère la branche stable :

~~~bash
git clone --branch native-2.5.0 https://github.com/JJCookieLabs-Group/LuminoLanguage.git
cd LuminoLanguage
~~~

### Windows

Installe MSYS2 ; ouvre le terminal **UCRT64** et installe les outils requis :

~~~bash
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-binutils mingw-w64-ucrt-x86_64-boost mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja
~~~

Dans PowerShell, depuis le dépôt, avec les outils UCRT64 accessibles :

~~~powershell
.\compile.bat
.\dist\lumino.exe --version
.\dist\lumino.exe examples\test.lmno
.\dist\lpm.exe --version
~~~

Conserve les DLL d'exécution fournies à côté des exécutables et les répertoires de packages nécessaires. Tu peux ajouter le dossier dist à ton PATH pour utiliser lumino et lpm directement.

### Linux

Avec un compilateur C++23, CMake, Boost et les dépendances de développement libcurl/OpenSSL nécessaires à LPM :

~~~bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
cmake --install build --prefix dist
./dist/lumino --version
~~~

Voir [README.md](README.md) et [NATIVE.md](NATIVE.md). Python n'est pas nécessaire pour exécuter le moteur natif.

### Commandes principales et éditeur

~~~text
lumino
lumino main.lmno
lumino run main.lmno
lumino check main.lmno
lumino main.lmno --check
lumino new PROJECT
lumino docs
lumino --version
lumino --benchmark
~~~

Sans argument, lumino ouvre la console interactive avec sa version, sa mention de copyright et Apache 2.0. Saisis exit() ou quit() pour la fermer. Les scripts ne reçoivent pas cette bannière dans leur sortie standard.

Dans VS Code, installe le VSIX Lumino 2.5.0 depuis un build réussi du dépôt. Un fichier .lmno enregistré peut être lancé avec Ctrl+F5 ou vérifié avec Ctrl+Shift+F5 dans une fenêtre de confiance. Voir [vscode-extension/](vscode-extension/).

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

Types usuels : `int` (précision arbitraire), `float`, `bool`, `string` / `str`, `char`, `byte`, `bytes`, `lst`, `tuple`, `dct`, `set`, `complex`, `any` et `void`. Constantes spéciales : `TRUE`, `FALSE`, `VOID`. Les modificateurs incluent `const` (empêche la réaffectation), `tmp` (durée de vie temporaire) et `global` (portée globale). `list` est un raccourci de déclaration, pas un type : le type de liste est `lst`. Le type `long` n'existe pas. Un `int` peut grandir au-delà de 64 bits ; une variable typée mais non initialisée ne peut pas être lue.

~~~lmno
const PI:(float)=3.14159265
tmp buffer:(string)=""
global score:(int)=0
~~~

## 5. Opérateurs

| Usage | Symboles |
| --- | --- |
| Calcul | `+ - * / /% % **` |
| Comparaison | `== != < <= > >=` |
| Logique | `AND OR NOT`, `!` |
| Bits | `BAND BOR XOR BNOT LSHIFT RSHIFT` |
| Affectation | `= += -=` et incréments (`++` / `--`) |

`/%` réalise la division entière vers le bas (floor) ; `/` représente la division normale. `%` calcule le modulo et `**` la puissance.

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

### Parcours de collections et sorties ciblées

~~~lmno
list values:(int)=[10,20,30]
for (value:(int) in values):{
    lumlan.cprint(value,"\n")
}

for (i:(int)=0,i<10,i++):{
    if(i==2):{<"for">:continue}
    if(i==5):{<"for">:break}
}
~~~

Les anciennes écritures break:<"for"> et continue:<"while"> restent disponibles. La cible désigne la boucle la plus proche du type indiqué dans la même fonction ; les formes nues break/continue ne sont pas prises en charge.

~~~lmno
switch (score):{
    case (75):{lumlan.cprint("Bravo\n")}
    default:{pass}
}
~~~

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

Une fonction sans résultat peut déclarer return:(VOID). La récursion est prise en charge. La notation return:(int) est également valide.

Dans function("f",(5)), le raccourci (5) est accepté comme un argument unique, mais dans une expression ordinaire (5) reste un entier. Un tuple variable peut être transmis directement : function("sum",args). Pour transmettre le tuple lui-même comme argument unique, utilise (args,).

### Paramètres par défaut et retours ciblés

~~~lmno
lumlan.defin("power",(x:(int),n:(int).default(2)),return:(int)):{
    <"power">:return x**n
}
assert(function("power",(5))==25)
assert(function("power",(5,3))==125)
~~~

### Lambdas et callbacks

~~~lmno
var square:(any)=lambda(n):n*n
assert(square(6)==36)

lumlan.defin("execute",(callback:(any)),return:(VOID)):{
    callback()
}
function("execute",(lambda():lumlan.cprint("Callback\n"),))
~~~

Les lambdas contiennent une expression, et peuvent capturer leur portée. Une fonction nommée est appelée par function("nom",(arguments)) plutôt que directement par nom(). Les fonctions exportées par un module initialisé s'appellent module.nom(...). Les arguments nommés généraux ne sont pas pris en charge.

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

Certaines conversions existent également en méthodes directes sur les chaînes, par exemple `"42".int()` et `'{"x":1}'.dict()`. Ces conversions analysent des données et n'exécutent pas du code. Pour les limites Unicode et toutes les fonctions, lis [docs/packages/SMANIP.md](docs/packages/SMANIP.md).

### Déclarations de collections typées (2.5.0)

~~~lmno
list numbers2:(int)=[1,2,3]
numbers2.append(4)
list mixed=[1,"hello",TRUE]
list empty
dict player={"name":"Lumino","score":0}
dict empty_dict
tuple coordinates:(int)=(10,20)
tuple single=(5,)
set ids:(int)={1,2,3}
set empty_set
~~~

Le type d'élément d'une liste ou d'un ensemble typé est vérifié lors des mutations et des affectations selon les conversions du moteur. Un tuple reste immuable. Un dictionnaire déclaré avec dict possède le type dct. L'expression {} représente par défaut un dictionnaire vide.

Accès usuels : numbers2[0], numbers2.len(), numbers2.contains(2), player["score"], player.keys(), player.add("level",1), player.del("level"). Pour une liste, append ajoute une valeur, del supprime par index et discard retire les occurrences d'une valeur.

Les conversions de données peuvent également produire tuple, set, bytes, complex ou bool. Exemple : "false".bool() analyse la valeur FALSE, contrairement à certaines anciennes propriétés de conversion qui suivent la vérité logique d'une chaîne. Les encodages Base64, Base64url, Hex, UTF-8/16/32, ASCII et Latin-1 sont documentés dans [docs/packages/SMANIP.md](docs/packages/SMANIP.md).

## 9. Modules et imports

### Imports groupés, alias et initialisation

~~~lmno
addm //lumlan, math, time// as //lumlan: ll, math: m//
#[ll, m, time]#.init()

ll.cprint(m.sqrt(81),"\n")
~~~

L'import groupé et l'initialisation groupée (RC4) s'effectuent de gauche à droite. Les alias non spécifiés gardent leur nom d'origine. Le groupe d'initialisation utilise les noms liés (donc les alias, pas les noms avant renommage). Les doublons sont rejetés ; l'initialisation est idempotente et ne possède pas de rollback global.

L'ancienne syntaxe addm //math// as //m// reste valide. La forme simple reste addm //math// puis math.init().

| Module intégré | Usage |
| --- | --- |
| lumlan | Console, déclarations de fonctions/classes |
| math | Fonctions mathématiques |
| random | Aléatoire |
| time | Temps, chronomètre, attente |
| filemgr | Fichiers et répertoires |
| OS | Système et chemins (auto-initialisé) |
| smanip | Manipulation et conversion de chaînes |
| rescon | Observation des ressources |

### Lazy loading : from-use

~~~lmno
addm //math// as //m//
var root:(float)=from #m# use {function("sqrt",(25,))}
m.init()
var pi:(float)=m.pi
~~~

addm enregistre le module ; init() l'initialise de façon persistante. Un accès sélectif à un module source non initialisé lit et analyse le fichier entier, compile ses déclarations, puis résout la déclaration demandée et ses dépendances à la demande. Les autres initialisations ne sont pas effectuées. Certaines instructions exécutables au niveau supérieur nécessitent une initialisation complète.

Les accès sélectifs à un module source non initialisé créent une portée temporaire par accès : ne compte pas dessus pour conserver un état entre deux appels. Après init(), from-use réutilise le module initialisé. Les modules natifs ne sont pas déchargés physiquement par from-use.

### Créer un module et utiliser QMA

Crée calculs.lmno à côté du programme principal :

~~~lmno
addm //lumlan//
lumlan.init()

lumlan.defin("double",(x:(int)),return:(int)):{
    return x*2
}
lumlan.defin("Calculer la somme",(a:(int),b:(int)),return:(int)):{
    return a+b
}
~~~

Dans main.lmno :

~~~lmno
addm //lumlan, calculs//
#[lumlan, calculs]#.init()
lumlan.cprint(calculs.double(21),"\n")
lumlan.cprint(calculs.#"Calculer la somme"#(12,30),"\n")
~~~

QMA (Quoted Member Access) permet un nom de membre littéral entre guillemets, après le point, notamment avec des espaces ou des caractères Unicode. Le nom est sensible à la casse ; les membres de module commençant par _ restent privés. QMA ne crée pas de nom d'affectation ou de type dynamique. Les modules locaux utilisent une portée distincte : passe une lambda lorsqu'un module doit rappeler une fonction du programme appelant.

Les fichiers de modules peuvent être placés à côté du programme ou dans modules/. lumWebsite, LGUI et ResSys sont des packages externes, et non des modules intégrés.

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

Les classes prennent en charge l'héritage simple, les méthodes et `self`. Le constructeur `init` initialise l'instance. Les énumérations sont également disponibles :

~~~lmno
enum Color:{RED,GREEN,BLUE}
assert(Color.GREEN.index==1)
~~~

Pour traiter une erreur :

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

Le module intégré `rescon` **observe** les ressources du processus Lumino. L'exemple suivant est destiné au moteur desktop :

~~~lmno
addm //lumlan//
addm //rescon//
lumlan.init()
rescon.init()
lumlan.cprint(rescon.report(),"\n")
lumlan.cprint(rescon.memory(),"\n")
lumlan.cprint(rescon.lvm_instructions(),"\n")
~~~

Fonctions documentées : `memory()` (mémoire résidente), `memory_peak()`, `memory_total()`, `memory_available()` (octets), `elapsed()` (temps réel depuis la création du runtime), `cpu_time()` (secondes CPU du processus), `cpu()` (moyenne en pourcentage, 100 % pour un cœur logique), `report()`, `modules()`, `is_loaded(name)`, `is_initialized(name)`. Compteurs : `vm_loops()`, `lvm_generic_loops()`, `lvm_instructions()`, `lvm_fast_calls()`, `lvm_tight_loops()`. Ils ne constituent pas une mesure de toutes les instructions machine.

**Non implémenté dans cette branche :** `rescon.limit_memory()`, `rescon.limit_time()`, `rescon.collect()`, `rescon.unload()` et `rescon.block`. Ce sont des idées de fonctionnalités futures, pas des commandes à utiliser ! Voir [docs/packages/RESCON.md](docs/packages/RESCON.md).

## 13. LumVM et LVS : comprendre le moteur

Le parseur convertit le code en représentation syntaxique, puis un compilateur produit du bytecode exécuté par **LuminoVM**. La voie générale utilise une pile ; les boucles compatibles peuvent bénéficier d'une spécialisation typée. Le **Lumino Value System** fournit des objets de valeur par type et la promotion des entiers en précision arbitraire.

~~~text
Source .lmno
    ↓
Lexeur / parseur
    ↓
Compilation
    ↓
Bytecode LumVM → exécution
              ↘ boucles compatibles : spécialisation typée
~~~

Lumino 2.5.0 utilise notamment des boucles typées à registres, des chemins compacts pour les appels, des arithmétiques vérifiées avec promotion BigInt et des dictionnaires/ensembles adaptatifs (CLVS-ADT). Les optimisations sont conditionnelles au code et aux types. Ce n'est pas un JIT et il n'y a pas de fichier bytecode persistant. `LUMINO_VM=0` désactive la spécialisation typée et conserve le bytecode générique, **pas** un interpréteur AST.

~~~powershell
.\dist\lumino.exe --lvm-opcodes
.\dist\lumino.exe --lvm-disassemble examples\test.lmno
~~~

Les options disponibles peuvent dépendre de l'exécutable compilé. Voir [LVS.md](LVS.md) et [CHANGELOG.md](CHANGELOG.md).

## 14. LPM, packages externes et ResSys

LPM est un exécutable distinct. Le registre public est [LuminoPackageRegistry](https://github.com/LuminoLanguage/LuminoPackageRegistry).

~~~powershell
lpm --version
lpm search
lpm info ResSys
lpm install ResSys
lpm list
lpm verify ResSys
lpm update ResSys
lpm uninstall ResSys
~~~

Pour installer une version précise, utilise lpm install ResSys@1.0.1. Les packages externes installés sont placés sous packages/ext/ ; les métadonnées intégrées résident sous packages/int/. LUMINO_HOME et LPM_REGISTRY peuvent configurer le stockage et le registre.

### Créer un package source

~~~powershell
lpm init monModule
cd monModule
# Modifier monModule.lmno et package.json.
lpm build
~~~

Le format source lmpkg-1 est un document JSON contenant le code source et ses métadonnées. Les versions comprennent trois composantes numériques. Le champ lumino: "2.3-dev1" est la valeur historique attendue par le LPM actuel pour les packages source, et non une garantie de compatibilité avec tous les moteurs. Les packages natifs lmpkg-2 contiennent un binaire dépendant de la plateforme. Lumino 2.5.0 utilise l'ABI privée v6 (identifiant lumino-private-6-adt-qma-cxx23-rc5-hpe) ; recompilation et toolchain correspondantes sont nécessaires. Le registre vérifie les empreintes SHA-256, qui ne sont pas des signatures cryptographiques indépendantes.

Voir [LPM.md](LPM.md), [NATIVE-SDK.md](NATIVE-SDK.md) et la documentation du registre. Ne charge que du code de confiance.

### Packages externes

- lumWebsite : génération de composants HTML, export statique, serveur HTTP local et API. Voir [docs/packages/WEBSITE.md](docs/packages/WEBSITE.md) et [docs/packages/API.md](docs/packages/API.md).
- LGUI : interface graphique native Win32, avec versions compatibles indiquées dans le registre.
- json : manipulation JSON ; LuminoDataBase : base de données expérimentale.
- olcompile : empaquetage autonome ; les fonctionnalités AOT expérimentales sont distinctes du moteur standard.
- ResSys 1.0.1 : contrôles coopératifs et ordonnanceur écrits en Lumino.

### ResSys — limites coopératives

Après l'installation du package expérimental ResSys 1.0.1 :

~~~lmno
addm //lumlan, ResSys//
#[lumlan, ResSys]#.init()

var count:(int)=0

lumlan.defin("step",(),return:(bool)):{
    count++
    return count<1000
}

ResSys.setAutoCheck(TRUE)
ResSys.setCheckInterval(0.01)
ResSys.limit({"time":5},"work",lambda():ResSys.runLoop(lambda():function("step",())))
lumlan.cprint(count,"\n")
~~~

ResSys fournit run, limit, check, convert, getActive, setAutoCheck, setCheckInterval, checkAll et runLoop. Les clés memory, memory_added, memory_available expriment des octets ; time et cpu_time des secondes ; cpu un pourcentage moyen.

runLoop alterne les appels du callback (TRUE continue, FALSE termine) et les contrôles périodiques ; il ne crée ni thread ni processus. Une tâche indivisible ne peut pas être interrompue entre deux contrôles. Les mesures sont celles du processus entier. Les PID ResSys sont virtuels. Ce package reste expérimental et ses tests d'exécution ne sont pas confirmés ; il ne constitue pas un sandbox.

[Documentation ResSys](https://github.com/LuminoLanguage/LuminoPackageRegistry/tree/main/packages/ResSys).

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

Enregistre le jeu sous `guess.lmno`, puis lance `lumino guess.lmno` avec le moteur natif. Dans un playground WebAssembly, vérifie la version effective du moteur : le navigateur ne dispose pas des mêmes fonctions système, DLL/SO ou ressources physiques. Le dossier [playground/](playground/) de ce dépôt est un éditeur statique distinct.

## 16. Limites et bonnes pratiques

Lumino 2.5.0 est la version stable basée sur RC5 HPE. La stabilité des builds doit être vérifiée pour la plateforme et les dépendances utilisées. Les modules natifs ne sont pas sandboxés ; `rescon` ne fixe pas de quotas stricts ; `ResSys` est coopératif ; le serveur `lumWebsite` n'est pas destiné à la production. Pas de JIT, pas de déchargement physique des DLL, pas de multiprocessing natif général ni d'arguments nommés généraux pour les fonctions utilisateur. Les limites Unicode dépendent des opérations.

Pour les performances, utilise `lumino --benchmark`, mesure plusieurs essais avec `time.start()`/`time.end(start)` et observe les compteurs LumVM. Une boucle optimisée peut être transformée ; compare des calculs et des configurations équivalents plutôt que des temps isolés.

Les exemples de cette édition ont été rapprochés de la référence et des exemples du moteur 2.5.0, mais n'ont pas été exécutés individuellement. Les anciens guides sont conservés à titre historique.

Sources : [LANGUAGE.md](LANGUAGE.md), [LVS.md](LVS.md), [docs/packages/RESCON.md](docs/packages/RESCON.md), [NATIVE.md](NATIVE.md), [LPM.md](LPM.md) et le dossier [examples/](examples/).
