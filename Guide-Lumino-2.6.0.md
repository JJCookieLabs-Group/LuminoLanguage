# Guide de programmation Lumino 2.6.0

**JJCookieLabs • Lumino Language • Décembre 2026**

Ce guide accompagne Lumino 2.6.0, un langage à typage dynamique ou explicite, exécuté par un moteur natif C++23. Il s'adresse aux débutants et aux développeurs qui connaissent déjà Python, Lua ou une ancienne version de Lumino. Les exemples utilisent la nouvelle syntaxe, sans mode de compatibilité historique.

## Sommaire

1. Installer et lancer Lumino
2. Premier programme, commentaires et affichage
3. Variables et types
4. Opérateurs et expressions
5. Conditions
6. Boucles
7. Fonctions
8. Chaînes de caractères
9. Listes, tuples, dictionnaires et ensembles
10. Entrées utilisateur
11. Erreurs et assertions
12. Classes et héritage
13. Modules et imports
14. Extensions de paquet
15. Mathématiques, temps et fichiers
16. LumVM et performances
17. Multitâche et communication
18. Gérer les paquets avec LPM 0.3
19. VS Code, débogueur et Playground
20. Migrer depuis Lumino 2.5
21. Exercices progressifs et solutions

## 1. Installer et lancer Lumino

Lumino utilise les fichiers `.lmno`. Le runtime `lumino` exécute les programmes; `lpm` gère les paquets. Python n'est pas nécessaire pour lancer le moteur natif.

### Windows x64

Dans PowerShell, télécharger le script officiel de l'installateur, l'examiner si nécessaire, puis l'exécuter :

```powershell
curl.exe --fail --location "https://raw.githubusercontent.com/JJCookieLabs-Group/LuminoLanguage/vsix/install-runtime.ps1" --output "$env:TEMP\install-runtime.ps1"
if ($LASTEXITCODE -eq 0) { powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$env:TEMP\install-runtime.ps1" }
```

La stratégie `Bypass` s'applique uniquement au nouveau processus PowerShell. Le programme d'installation vérifie le SHA-256 du paquet et installe le runtime et LPM dans `%LOCALAPPDATA%\Lumino` sans droits d'administrateur. Il conserve les paquets externes déjà présents dans ce répertoire. Il ne contient pas l'extension VS Code.

Rouvrir le terminal, puis vérifier :

```powershell
lumino --version
lpm --version
lumino main.lmno
```

### Linux, à partir des sources

Sur Debian/Ubuntu, installer un compilateur récent supportant C++23, CMake, Boost, pkg-config et les bibliothèques de développement curl/OpenSSL. Adapter les noms de paquets à sa distribution. Construire depuis la branche officielle correspondant à la version souhaitée :

```bash
git clone https://github.com/JJCookieLabs-Group/LuminoLanguage.git
cd LuminoLanguage
# Contrôler que la révision correspond bien à Lumino 2.6.0.
bash compile-linux.sh
./dist/lumino --version
./dist/lpm --version
./dist/lumino main.lmno
```

Le script construit, teste et installe localement dans `dist/`. Ne pas confondre la branche de développement et la version exacte du runtime distribué.

### Navigateur

Ouvrir [Lumino Playground](https://luminolanguage.github.io/playground/), choisir le moteur 2.6.0 / WASM, saisir le code et cliquer sur Run. Le moteur WebAssembly permet de tester les bases sans installation. Il ne prend pas en charge les threads natifs, DLL, accès au système et fichiers réels de la même façon que le runtime PC.

## 2. Premier programme

Enregistrer ce code dans `main.lmno` :

```lmno
addm //Console//
Console.init()
Console.println("Hello World!")
```

`addm` enregistre un module, `init()` l'initialise et `println()` affiche une ligne. Pour un seul appel, on peut aussi écrire directement :

```lmno
from #Console# use {println("Bonjour Lumino !")}
```

Commentaires et blocs :

```lmno
^ Ceci est un commentaire. ^
var message:(string)="Bonjour"
if (TRUE):{
    from #Console# use {println("\f{message}, Julien !")}
}
```

Les commentaires sont entourés de `^`. Les blocs ont la forme `:{ ... }`. Les instructions sont séparées par une nouvelle ligne ou un point-virgule. Les expressions peuvent être insérées dans une chaîne avec `\f{expression}`. La casse est importante.

## 3. Variables et types

```lmno
var age:(int)=12
var height:(float)=1.52
var name:(string)="Lumino"
var letter:(char)="L"
var active:(bool)=TRUE
const limit:(int)=100
var inferred=42
dynamique value="texte"
value=123
assert(age==12 AND inferred==42 AND value==123)
from #Console# use {println(name, " : ", limit)}
```

| Type | Rôle | Exemple |
|---|---|---|
| `int` | Entier de précision arbitraire | `2**128` |
| `float` | Nombre flottant | `3.14` |
| `bool` | Booléen | `TRUE`, `FALSE` |
| `string`, `str` | Texte Unicode | `"你好"` |
| `char` | Caractère | `"A"` |
| `byte`, `bytes` | Octet ou suite d'octets | `255`, `"[0,255]".bytes()` |
| `lst` | Liste mutable | `[1,2,3]` |
| `tuple` | Tuple | `(1,2)`, `(1,)` |
| `dct` | Dictionnaire | `{"score":30}` |
| `set` | Ensemble d'éléments uniques | `set([1,1,2])` |
| `complex` | Nombre complexe | `complex(1,2)` |
| `any` | Type libre | `VOID`, un nombre, une liste… |
| `VOID` | Absence de valeur, type de retour sans valeur | `return:(VOID)` |

`var x:(int)` sans initialisation ne peut pas être lu avant qu'une valeur soit assignée. `const` empêche la réaffectation du nom, mais pas forcément la mutation de l'objet contenu. `dynamique` déclare une variable initialisée de type `any`. `tmp` et `global` existent aussi comme modificateurs de déclaration; préférer des variables locales lorsque possible.

## 4. Opérateurs

```lmno
assert(7+3==10)
assert(7-3==4)
assert(7*3==21)
assert(7/%3==2)
assert(-7/%3==-3)
assert(-7%3==2)
assert(2**10==1024)
assert(3<5 AND NOT FALSE)
assert((10 BAND 12)==8)
assert((1 LSHIFT 8)==256)
var n:(int)=0
n++
n+=4
assert(n==5)
```

- Calcul : `+`, `-`, `*`, `/` (division ordinaire), `/%` (division entière vers le bas), `%`, `**`.
- Comparaison : `==`, `!=`, `<`, `<=`, `>`, `>=`.
- Logique : `AND`, `OR`, `NOT` (ou `!`), appartenance `in`.
- Bits : `BAND`, `BOR`, `XOR`, `BNOT`, `LSHIFT`, `RSHIFT`.
- Affectation : `=`, `+=`, `-=`, `++`, `--`.

Les entiers ne débordent pas à 32 ou 64 bits : ils peuvent grandir, dans les limites de la mémoire et des ressources. Les flottants sont approximatifs : éviter une égalité exacte après un calcul décimal lorsque l'arrondi importe. Les comparaisons des valeurs non calculables/infinies peuvent lever une erreur NCV; utiliser les prédicats du module `math`.

## 5. Conditions

```lmno
var score:(int)=17
var mention:(string)
if (score>=16):{
    mention="Très bien"
}else (if (score>=14)):{
    mention="Bien"
}else():{
    mention="À améliorer"
}
assert(mention=="Très bien")
from #Console# use {println(mention)}
```

Le bloc `else()` sert de dernier recours. Ne pas écrire `elif` comme en Python. Les conditions peuvent être combinées avec `AND`, `OR` et `NOT`.

## 6. Boucles

```lmno
var sum:(int)=0
for (var i:(int)=1,i<=10,i++):{
    sum+=i
}
assert(sum==55)
var remaining:(int)=3
while (remaining>0):{
    remaining--
}
assert(remaining==0)
list names:(string)=["Alice","Bob","Julien"]
for (name:(string) in names):{
    from #Console# use {println(name)}
}
```

Un `for` numérique contient l'initialisation, la condition et l'actualisation. Pour parcourir une collection, utiliser `for (élément:(type) in collection)`. `break` quitte une boucle, `continue` passe à l'itération suivante; les cibles explicites sont utiles dans les boucles imbriquées :

```lmno
var count:(int)=0
for (var i:(int)=0,i<10,i++):{
    if (i%2==1):{continue:<"for">}
    count++
    if (count==3):{break:<"for">}
}
assert(count==3)
```

## 7. Fonctions

Une fonction reçoit des arguments et renvoie éventuellement une valeur. En 2.6, elle se déclare directement et s'appelle par son nom :

```lmno
function add(a:(int),b:(int);return:(int)):{
    return a+b
}
function hello(;return:(VOID)):{
    from #Console# use {println("Bonjour !")}
}
function factorial(n:(int);return:(int)):{
    if (n<=1):{return 1}
    return n*factorial(n-1)
}
hello()
assert(add(20,22)==42)
assert(factorial(5)==120)
```

Le `;` sépare les paramètres du type retourné. Une fonction sans paramètre commence par `;`. `main()` est une fonction ordinaire : il faut l'appeler explicitement. Les paramètres peuvent avoir des valeurs par défaut :

```lmno
function greet(default(name:(string)="Lumino");return:(string)):{
    return "Bonjour "+name
}
function main(;return:(VOID)):{
    assert(greet()=="Bonjour Lumino")
    assert(greet("Julien")=="Bonjour Julien")
}
main()
```

## 8. Chaînes de caractères

```lmno
var text:(string)="aé漢🙂"
assert(text.len()==4)
assert(text[0]=="a")
assert(text[-1]=="🙂")
assert(text[1:3]=="é漢")
assert("é" in text)
addm //smanip//
smanip.init()
assert("lumino".smanip.upper()=="LUMINO")
assert("42".int()==42)
assert("é".smanip.encode("hex")=="c3a9")
from #Console# use {println("Taille : \f{text.len()}")}
```

Les indices commencent à zéro. Un indice négatif part de la fin; la borne finale d'une tranche est exclue. Les opérations Unicode comptent des points de code, pas forcément des caractères visuellement indivisibles (un accent combinant peut être un deuxième point de code). Les encodages UTF-8/UTF-16/UTF-32 et Base64 sont accessibles via `smanip.encode`.

## 9. Collections

### Listes

```lmno
list numbers:(int)=[5,2,9,1,3]
numbers.append(7)
numbers.sort()
assert(numbers==[1,2,3,5,7,9])
numbers.reverse()
assert(numbers[0]==9)
assert(numbers.len()==6)
```

Une liste déclarée avec `:(int)` impose un type d'élément; sans annotation ou avec `:(any)`, elle peut contenir des types variés. `sort()` et `reverse()` modifient la liste en place. Ne pas enchaîner `numbers.sort().reverse()` : `sort()` ne renvoie pas une liste à trier.

### Tuples, dictionnaires et ensembles

```lmno
tuple point:(int)=(10,20)
var singleton:(tuple)=(5,)
assert(point[1]==20 AND singleton.len()==1)
dict scores={"Alice":12,"Bob":16}
scores["Julien"]=18
assert(scores["Julien"]==18)
assert("Alice" in scores)
set unique:(int)={1,2,2,3}
unique.add(4)
assert(unique.len()==4 AND 4 in unique)
```

Un tuple contient des éléments non réaffectables par index, un dictionnaire associe clés et valeurs, un ensemble élimine les doublons. `set([1,1,2])` construit aussi un ensemble. `(5,)` est un tuple à un élément; `(5)` est seulement un entier.

### Références, copies et modifications

```lmno
list original:(int)=[1,2,3]
var alias:(lst)=original
alias[0]=99
assert(original[0]==99)
var copy:(lst)=original.copy()
copy[0]=1
assert(original[0]==99 AND copy[0]==1)
list nested=[[1],[2]]
var deep:(lst)=nested.deepCopy()
deep[0].append(3)
assert(nested[0]==[1] AND deep[0]==[1,3])
```

Une affectation d'une collection peut partager le même objet. `copy()` copie le conteneur; `deepCopy()` recopie aussi les collections imbriquées. Les références vers des objets mutables partagés méritent une attention particulière.

## 10. Entrées utilisateur et Console

```lmno
addm //Console//
Console.init()
var name:(string)=Console.question("Comment t'appelles-tu ? ")
Console.println("Bonjour "+name)
```

`Console.question` renvoie une chaîne. `Console.scan(variable)` lit dans une variable déjà déclarée, avec conversion vers son type. `print` affiche sans saut de ligne, `println` avec saut de ligne, `printf` met en forme :

```lmno
addm //Console//
Console.init()
Console.printf("%s : %.2f ms\n","Temps",12.345)
```

Le module propose aussi `clear`, `color`, `colorReset`, `delete` et `lumino` pour le terminal. Les effets ANSI sont supprimés lorsque la sortie est redirigée. L'entrée interactive est réservée à l'interpréteur principal et n'est pas disponible dans une session de debug native.

## 11. Erreurs et assertions

```lmno
var caught:(bool)=FALSE
try:{
    var x:(int)=0
    var result:(int)=10/%x
}except():{
    caught=TRUE
}finally:{
    from #Console# use {println("Calcul terminé")}
}
assert(caught)
```

`try` exécute un bloc, `except()` traite une erreur et `finally` effectue un nettoyage. `raise("message")` crée une erreur; `assert(condition)` arrête le programme si la condition est fausse. L'erreur avec sa ligne est utile pour déboguer. Éviter de masquer toutes les erreurs sans les traiter.

## 12. Classes et héritage

```lmno
class Counter:{
    var value:(int)=0
    function init(start:(int);return:(VOID)):{
        self.value=start
    }
    function increment(;return:(VOID)):{
        self.value++
    }
    function get(;return:(int)):{return self.value}
}
var counter:(Counter)=Counter(41)
counter.increment()
assert(counter.get()==42)
```

`class` définit un type objet. `init` est le constructeur et `self` désigne l'instance actuelle. `extends` permet de réutiliser une classe :

```lmno
class Person:{
    var name:(string)
    function init(n:(string);return:(VOID)):{self.name=n}
    function greet(;return:(string)):{return self.name}
}
class Student extends Person:{
    function init(n:(string);return:(VOID)):{super.init(n)}
    function greet(;return:(string)):{return super.greet()+" !"}
}
var s:(Student)=Student("Julien")
assert(s.greet()=="Julien !")
```

Si la classe dérivée ne définit pas de constructeur, elle hérite de celui de la classe parente. Si elle en définit un, `super.init(...)` appelle explicitement le parent.

## 13. Modules et imports

### Accès persistant avec `addm`

```lmno
addm //Console, math, time// as //math: m//
#[Console, m, time]#.init()
assert(m.sqrt(81)==9.0)
Console.println(m.pi)
```

L'alias `m` remplace le nom du module dans cette portée. `#[...]#.init()` initialise plusieurs modules dans l'ordre.

### Imports sélectifs sans `addm`

```lmno
from //math// load {sqrt}
from #Console# use {println(sqrt(49))}
var pi:(float)=from #math# use {pi}
assert(pi>3.14 AND pi<3.15)
```

`from //module// load {nom}` charge et initialise le module une fois, puis lie le nom sélectionné dans la portée actuelle. `from #module# use {expression}` accède temporairement au membre ou au résultat de son appel, sans déclarer automatiquement l'espace de noms du module. Les deux formes n'exigent pas `addm`. Pour accéder plusieurs fois au module complet, utiliser `addm` et `init`.

### Créer son premier module local

Créer `calculs.lmno` à côté de `main.lmno` :

```lmno
function double(x:(int);return:(int)):{return x*2}
```

Dans `main.lmno` :

```lmno
from //calculs// load {double}
assert(double(21)==42)
from #Console# use {println(double(21))}
```

Les modules locaux peuvent également être placés dans un sous-dossier `modules/`. Les noms privés (commençant par `_`) ne sont pas exportés. Les modules locaux ont priorité sur les paquets installés; attention aux collisions de noms.

## 14. `pkgExtension` : méthodes de paquet

Les fonctions ordinaires restent le choix courant. `pkgExtension` fournit un espace de noms distinct, notamment pour des méthodes dont le nom contient des espaces ou de l'Unicode.

```lmno
addm //pkgExtension, Console//
#[pkgExtension, Console]#.init()
pkgExtension.defin("double spécial",(x:(int)),return:(int)):{
    return x*2
}
assert(pkgExtension.method("double spécial",(21,))==42)
Console.println(pkgExtension.method("double spécial",(7,)))
```

Le deuxième argument de `method` est un tuple. Employer `(21,)` pour un seul paramètre et `()` pour zéro paramètre. Les méthodes exportées d'un module initialisé se consultent via `module.pkgExtension.method(...)`. Elles ne deviennent pas des fonctions ordinaires globales.

## 15. Modules utiles

### `math`

```lmno
addm //math//
math.init()
assert(math.sqrt(81)==9.0)
assert(math.isqrt(104729)==323)
assert(math.gcd(12,18)==6)
assert(math.fsum([1e16,1.0,-1e16])==1.0)
from #Console# use {println(math.pi)}
```

`math` contient des fonctions de calcul, constantes, trigonométrie et tests de valeurs spéciales. `isqrt` renvoie la racine carrée entière. `fsum` améliore la précision des sommes flottantes.

### `time` : mesurer un calcul

```lmno
addm //time, Console//
#[time, Console]#.init()
var start:(float)=time.start()
var total:(int)=0
for(var i:(int)=0,i<100000,i++):{total+=i}
var ms:(float)=time.end(start)*1000
assert(total==4999950000)
Console.printf("Temps : %.2f ms\n",ms)
```

`time.start()` puis `time.end(start)` renvoie le temps écoulé en secondes. Multiplier par 1000 pour obtenir des millisecondes. Éviter les affichages pendant une boucle mesurée. `time.sleep(seconds)` permet une pause.

### `filemgr` : lire et écrire un fichier

Cet exemple utilise un nouveau fichier de démonstration dans le répertoire courant. Il refuse de remplacer un fichier du même nom.

```lmno
addm //filemgr//
filemgr.init()
var path:(string)="lumino-guide-demo.txt"
if (NOT filemgr.exists(path)):{
    filemgr.write(path,"Bonjour\n")
    filemgr.append(path,"Lumino 2.6\n")
    assert(filemgr.isfile(path))
    from #Console# use {println(filemgr.read(path))}
    filemgr.delete(path)
}else():{
    from #Console# use {println("Le fichier existe déjà.")}
}
```

`read`, `write`, `append`, `exists`, `listdir`, `mkdir`, `readbytes`, `writebytes`, `delete`, `join` sont disponibles. `write` écrase le fichier existant : toujours vérifier le chemin et préserver les données importantes. Les opérations se font avec les droits du processus; WASM utilise un système de fichiers différent.

### `smanip`, `random`, `OS`, `rescon`

`smanip` traite textes, conversions et encodages; `random` fournit des fonctions aléatoires; `OS` donne accès à certaines fonctions du système local; `rescon` mesure les ressources du runtime et permet d'inspecter son fonctionnement. Les modules internes sont livrés avec le runtime. Les modules externes tels que `LGUI` ou `lumWebsite` nécessitent des paquets compatibles, à vérifier avec LPM.

## 16. LumVM et performances

La Lumino Virtual Machine (LumVM) exécute et optimise des instructions du programme. Certaines fonctions et boucles utilisent des chemins rapides, par exemple des registres locaux et des boucles spécialisées. Les opérations complexes peuvent revenir à un moteur générique préservant les sémantiques. Les technologies CLVS, LAVS et LVCS concernent la représentation et l'exécution des valeurs.

```lmno
addm //Console, rescon//
#[Console, rescon]#.init()
function twice(x:(int);return:(int)):{return x*2}
var total:(int)=0
for(var i:(int)=0,i<10000,i++):{total+=twice(i)}
assert(total==99990000)
Console.println("VM active : ",rescon.vm_enabled())
Console.println("Boucles optimisées : ",rescon.vm_loops())
```

Pour améliorer les performances :

- Choisir autant que possible les types précis dans les boucles de calcul.
- Utiliser les opérations natives de collection (`sort`, `set`, etc.) plutôt que de réinventer des algorithmes coûteux.
- Mesurer plusieurs exécutions, avec des entrées identiques, sans impression dans le chronométrage.
- Vérifier le résultat avant de comparer la vitesse; un benchmark ne prouve pas qu'un langage est plus rapide pour toutes les tâches.
- Ne pas forcer des variables d'environnement internes dans un programme normal. `LUMINO_VM=0` peut servir à comparer le comportement générique lors d'un diagnostic.

## 17. Multitâche

Le module `multitasks` est expérimental et fonctionne avec le runtime natif. Il utilise un groupe de threads réutilisables. Chaque worker possède un environnement Lumino isolé, sans mémoire mutable partagée avec l'interpréteur principal.

```lmno
addm //Console, multitasks//
#[Console, multitasks]#.init()
function square(x:(int);return:(int)):{return x*x}
var a:(int)=multitasks.thread(square,(12,))
var b:(int)=multitasks.thread(square,(13,))
multitasks.start(a)
multitasks.start(b)
multitasks.joinAll()
assert(multitasks.result(a)==144 AND multitasks.result(b)==169)
Console.println(multitasks.result(a), ", ",multitasks.result(b))
multitasks.release(a)
multitasks.release(b)
```

Un thread se crée, se démarre, puis se termine ou est annulé. `result` récupère une copie du résultat, `status` renvoie par exemple `DONE`, `FAILED` ou `CANCELLED`. `release` libère la tâche terminée. Pour les tâches de calcul, commencer avec environ `multitasks.cpu_count()` workers; créer davantage de threads ne garantit pas plus de vitesse. Le pool a une borne par défaut de 64 threads et une table de 1024 tâches retenues au maximum. Le pool est configurable avec `LUMINO_MULTITASKS_POOL_SIZE` (1 à 1024), dans les limites de la machine.

### Communiquer avec un channel

```lmno
addm //multitasks//
multitasks.init()
function produce(channel:(int);return:(VOID)):{
    assert(multitasks.send(channel,[1,2,3],2))
    multitasks.close(channel)
}
var ch:(int)=multitasks.channel(1)
var task:(int)=multitasks.thread(produce,(ch,))
multitasks.start(task)
var received:(tuple)=multitasks.receive(ch,2)
assert(received[0] AND received[1]==[1,2,3])
multitasks.join(task)
multitasks.release(task)
multitasks.releaseChannel(ch)
```

`receive` renvoie `(TRUE, valeur)` ou `(FALSE, VOID)`. La capacité du channel borne le nombre de messages, pas le nombre d'octets. Fermer puis vider un channel permet de le libérer. Des délais d'attente et `setTimeout` limitent les tâches; `stop` demande une annulation coopérative. `setMemoryLimit` encadre la mémoire gérée estimée, pas la RAM physique totale.

Lumino partage efficacement certaines grosses collections et chaînes grâce au **Copy-On-Write** (COW 🐄) : lors d'une modification, les données sont détachées pour préserver l'isolation. Une mutation d'un worker n'affecte pas les collections du programme principal. Les valeurs cycliques, certaines classes/closures et les modules natifs externes ne sont pas transférables; éviter les blocages entre workers. Ce n'est pas un bac à sable de sécurité.

## 18. LPM 0.3 : gestion des paquets

Vérifier la version cible avant l'installation d'un paquet. Ces commandes de routage nécessitent LPM 0.3 ; si `lpm --version` affiche 0.2, mettre à jour le runtime et LPM avant de les utiliser :

```text
lpm --version
lpm --runtime-version
lpm search
lpm versions NOM_DU_PAQUET
lpm info NOM_DU_PAQUET
lpm install NOM_DU_PAQUET
lpm list --ext
lpm verify NOM_DU_PAQUET
```

`NOM_DU_PAQUET` est à remplacer par le nom choisi dans le registre. Il est possible de fixer une version avec `lpm install NOM_DU_PAQUET@1.2.3`, si elle existe et est compatible. `lpm update NOM_DU_PAQUET`, `lpm update --all` et `lpm uninstall NOM_DU_PAQUET` gèrent le cycle de vie.

LPM 0.3 sélectionne la version numérique compatible la plus élevée, en tenant compte des dépendances ainsi que des variantes disponibles. Les anciens index `lpr-1` restent pris en charge. Toutefois, un paquet source conçu pour l'ancienne syntaxe peut nécessiter une migration et un paquet natif doit correspondre à la plateforme et à l'ABI complète du runtime. Garder `lumino` et `lpm` issus du même build.

Pour développer un paquet local :

```text
lpm init monmodule
cd monmodule
# Modifier monmodule.lmno et package.json.
lpm build
lpm install monmodule-0.1.0.lmpkg
```

Le manifeste créé par LPM 0.3 comprend notamment le nom, la version, le format du paquet et la plage de compatibilité (`runtime_range`). Le registre officiel est [LuminoPackageRegistry](https://github.com/LuminoLanguage/LuminoPackageRegistry). Consulter les métadonnées et vérifier les empreintes des paquets; un SHA-256 garantit l'intégrité par rapport à une référence de confiance, pas la sécurité du code lui-même. Les paquets sont exécutés avec les droits du processus. Un paquet natif peut contenir du code machine.

## 19. VS Code et Playground

L'extension officielle VSIX fournit la coloration de syntaxe, une autocomplétion simple, l'exécution du fichier `.lmno` courant et un débogueur utilisant le runtime installé. Elle n'embarque ni LPM ni le runtime. Télécharger le VSIX depuis les distributions du [dépôt officiel](https://github.com/JJCookieLabs-Group/LuminoLanguage/tree/vsix/downloads), puis dans VS Code :

1. Ouvrir Extensions (`Ctrl+Shift+X`), menu `…`, puis **Installer à partir de VSIX**.
2. Sélectionner le fichier `lumino-2.6.0.vsix`.
3. Ouvrir `main.lmno`, utiliser le bouton Play pour exécuter. Le runtime doit être sur PATH; sinon définir `lumino.executablePath`.
4. Placer un point d'arrêt, puis F5 et choisir Lumino pour déboguer.

Exemple de configuration `.vscode/launch.json` :

```json
{
  "version": "0.2.0",
  "configurations": [
    {
      "type": "lumino",
      "request": "launch",
      "name": "Lumino : fichier actuel",
      "program": "${file}",
      "stopOnEntry": true
    }
  ]
}
```

Le débogueur inspecte les variables et permet de continuer, d'entrer dans une fonction et de passer à l'instruction suivante. Il couvre le fichier principal et l'interpréteur principal, pas tous les modules importés ni les workers. Pas d'entrée utilisateur interactive durant le debug natif, ni de modification des variables ou de points d'arrêt conditionnels.

Le Playground est particulièrement utile pour partager de courts exercices. Les programmes dépendant de l'OS, des threads, de DLL ou d'un paquet externe doivent être testés sur le runtime de bureau correspondant.

## 20. Migrer depuis Lumino 2.5

| 2.5 et versions antérieures | 2.6.0 recommandé |
|---|---|
| `addm //lumlan//`, `lumlan.init()` | `addm //Console//`, `Console.init()` |
| `lumlan.cprint("texte\n")` | `Console.println("texte")` |
| `lumlan.cscan(variable)` | `Console.scan(variable)` |
| `lumlan.defin("f",(x:(int)),int):{...}` | `function f(x:(int);return:(int)):{...}` |
| `function("f",(2,))` | `f(2)` |
| `lumlan.class(name:(string)="C"):{...}` | `class C:{...}` |
| méthodes nommées spéciales | `pkgExtension.defin(...)`, `pkgExtension.method(...)` |
| imports sélectifs avec un `addm` préalable | `from //module// load {nom}` ou `from #module# use {appel()}` |

Le mode historique est désactivé par défaut. Pour faciliter temporairement une migration :

```powershell
$env:LUMINO_LEGACY="1"
lumino ancien.lmno
Remove-Item Env:LUMINO_LEGACY
```

Sous Linux, `LUMINO_LEGACY=1 lumino ancien.lmno` limite l'activation à la commande. Migrer ensuite le code et les dépendances plutôt que de conserver ce mode. Les anciens exemples qui utilisent `lumlan` peuvent ne pas fonctionner directement. Les nouveaux programmes de ce guide ont été testés sans ce mode.

## 21. Exercices progressifs

### Exercice A — Somme des nombres pairs

Réaliser une fonction recevant un entier `n` et retournant la somme des nombres pairs entre 0 et `n`.

```lmno
function sum_even(n:(int);return:(int)):{
    if (n%2==1):{n--}
    var result:(int)=0
    for(var i:(int)=n,i>=0,i-=2):{result+=i}
    return result
}
assert(sum_even(7)==12)
assert(sum_even(1000)==250500)
```

### Exercice B — Tester un nombre premier

```lmno
function is_prime(n:(int);return:(bool)):{
    if(n<2):{return FALSE}
    if(n==2):{return TRUE}
    if(n%2==0):{return FALSE}
    for(var i:(int)=3,i*i<=n,i+=2):{
        if(n%i==0):{return FALSE}
    }
    return TRUE
}
assert(is_prime(104729) AND NOT is_prime(15))
assert(NOT is_prime(1))
```

### Exercice C — Supprimer les doublons en conservant l'ordre

```lmno
function unique(list items:(any);return:(lst)):{
    list result:(any)
    for(item:(any) in items):{
        if(NOT (item in result)):{result.append(item)}
    }
    return result
}
assert(unique([1,2,2,3,1,4,3])==[1,2,3,4])
```

### Exercice D — Le deuxième plus grand nombre distinct

```lmno
function second_largest(list numbers:(any);return:(any)):{
    var unique:(set)=set(numbers)
    list items:(any)
    for(n:(any) in unique):{items.append(n)}
    if(items.len()<2):{return VOID}
    items.sort()
    return items[items.len()-2]
}
assert(second_largest([10,5,20,20,8])==10)
assert(second_largest([4,4])==VOID)
```

### Exercice E — Compter les voyelles

```lmno
function count_vowels(text:(string);return:(int)):{
    var vowels:(string)="aeiouyAEIOUY"
    var count:(int)=0
    for(c:(char) in text):{if(c in vowels):{count++}}
    return count
}
assert(count_vowels("Lumino 2.6")==3)
```

### Projets pour aller plus loin

- Un gestionnaire de notes dans un dictionnaire, avec moyenne et classement.
- Un carnet de contacts persistant dans un fichier de données (avec sauvegarde avant modification).
- Un petit outil de chronométrage comparant une boucle générique et une fonction optimisée, avec vérification des résultats.
- Un calcul par lots avec `multitasks`, puis comparaison du mode séquentiel et multithread.
- Une application graphique avec un paquet LGUI compatible et la documentation de l'API du paquet.

## Références officielles

- [Dépôt LuminoLanguage](https://github.com/JJCookieLabs-Group/LuminoLanguage)
- [Site et Playground](https://luminolanguage.github.io/)
- [Registre LPR](https://github.com/LuminoLanguage/LuminoPackageRegistry)
- Références du dépôt : `SYNTAX_260.md`, `docs/packages/CONSOLE.md`, `docs/packages/MULTITASKS.md`, `LPR_ROUTING.md`, `DEBUGGER.md`, `docs/packages/FILEMGR.md`, `INSTALL-RUNTIME.md`.

**Note de version :** les fonctionnalités qui nécessitent un paquet externe ou un environnement spécifique ne sont pas garanties sur toutes les plateformes. L'éventuelle commande `lumino --mdl ... --gui` est une évolution distincte : elle n'est pas présumée disponible dans le runtime de référence de ce guide.

**Validation du guide :** les 35 blocs de code Lumino ont été exécutés avec succès sous Linux sur le moteur 2.6.0 (révision `a1c9cfdf`), avec `LUMINO_LEGACY=0`, LumVM et LumVM locale activées. Les exemples interactifs ont reçu une entrée simulée, et les exemples de fichiers et modules locaux ont été placés dans des dossiers temporaires. Les commandes de configuration Windows, VS Code, installation de paquets distants et le comportement dans le navigateur ne faisaient pas partie de cette vérification d’exécution.
