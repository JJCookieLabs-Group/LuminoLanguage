# Apprendre à programmer en Lumino

**Lumino 2.1 — Guide du développeur**  
Développé par JJCookieLabs · Version expérimentale

Lumino est un langage de programmation généraliste et modulaire. Ses fichiers portent l’extension `.lmno`. Ce guide présente les bases du langage et les fonctionnalités documentées dans la version 2.1.

- [Dépôt GitHub](https://github.com/JJCookieLabs/LuminoLanguage)
- [Référence du langage](https://github.com/JJCookieLabs/LuminoLanguage/blob/main/LANGUAGE.md)
- [Exemples](https://github.com/JJCookieLabs/LuminoLanguage/tree/main/examples)

## 1. Installation et exécution

Pour utiliser le runtime Python du dépôt, installe Python 3.13 ou une version ultérieure, puis exécute :

```powershell
git clone https://github.com/JJCookieLabs/LuminoLanguage.git
cd LuminoLanguage
python lumino.py --version
```

Crée un fichier `main.lmno`. Pour l’exécuter :

```powershell
python lumino.py main.lmno
```

Pour vérifier sa syntaxe sans l’exécuter :

```powershell
python lumino.py main.lmno --check
```

Sous Windows, `compile.bat` permet de construire `dist/lumino.exe` avec PyInstaller. Le runtime sans argument ouvre une console interactive. Pour quitter cette console, utilise `exit()` ou `quit()`.

Pour la coloration syntaxique, recherche Lumino Syntax Highlighting dans VS Code, ou ouvre le dossier `vscode` du dépôt et appuie sur F5 pour lancer l’extension en mode développement.

## 2. Hello World

```lmno
addm //lumlan//
lumlan.init()
lumlan.cprint("Hello World!\n")
```

`addm` enregistre un module. `lumlan.init()` initialise le module principal. `cprint` affiche du texte et `\n` représente un retour à la ligne.

Les commentaires sont délimités par des accents circonflexes :

```lmno
^ Ceci est un commentaire ^
```

## 3. Variables et types

```lmno
var age:(int)=12
var pi:(float)=3.14
var name:(string)="Lumino"
var numbers:(lst)=[1,2,3]
var inferred=42
var dynamic:(any)=VOID
```

| Type | Description |
|---|---|
| `int` | Entier de précision arbitraire, limité par les ressources disponibles |
| `float` | Nombre à virgule flottante |
| `string` | Chaîne de caractères |
| `lst` | Liste mutable |
| `tuple` | Collection ordonnée immuable |
| `set` | Ensemble |
| `bytes` | Séquence d’octets immuable |
| `byte` | Entier de 0 à 255 |
| `char` | Un point de code Unicode |
| `complex` | Nombre complexe |
| `any` | Type dynamique |

Les valeurs booléennes s’écrivent `TRUE` et `FALSE`. `VOID` représente notamment l’absence de valeur. Une variable déclarée sans valeur doit être initialisée avant sa lecture.

### Modificateurs

```lmno
var MAX:(const int)=100
var counter:(global int)=0
if (TRUE):{
    var temporary(tmp int)=10
}
```

- `const` empêche la réaffectation ou la suppression de la liaison, mais ne rend pas les objets mutables immuables.
- `global` désigne la portée du module courant.
- `tmp` limite la durée de vie de la liaison à sa portée, avec les particularités de module et de REPL décrites dans la référence.
- Sans type explicite, le type est inféré et reste fixe, sauf utilisation de `any`.

## 4. Opérateurs

| Catégorie | Opérateurs |
|---|---|
| Arithmétique | `+`, `-`, `*`, `/`, `/%`, `%`, `**` |
| Comparaison | `==`, `!=`, `<`, `>`, `<=`, `>=` |
| Logique | `AND`, `OR`, `NOT` |
| Bit à bit | `BAND`, `BOR`, `XOR`, `BNOT`, `LSHIFT`, `RSHIFT` |
| Incrémentation | `++`, `--`, `+=` |

`/%` est la division entière par plancher. `//` est réservé à la syntaxe des modules.

```lmno
addm //lumlan//
lumlan.init()
var x:(int)=10
x+=5
x++
lumlan.cprint("Result: \f{x}\n")
```

## 5. Affichage, interpolation et saisie

```lmno
addm //lumlan//
lumlan.init()
var name:(string)
lumlan.cprint("Your name: ")
lumlan.cscan(name)
lumlan.cprint("Hello \f{name}!\n")
```

L’interpolation `\f{expression}` permet d’insérer le résultat d’une expression dans une chaîne. Les spécificateurs de format avancés ne sont pas pris en charge.

## 6. Conditions

```lmno
addm //lumlan//
lumlan.init()
var score:(int)=15
if (score>15):{
    lumlan.cprint("Excellent\n")
}else (if (score>=10)):{
    lumlan.cprint("Passed\n")
}else():{
    lumlan.cprint("Try again\n")
}
```

Les blocs commencent par `:{` et se terminent par `}`. La structure `switch` est également disponible :

```lmno
addm //lumlan//
lumlan.init()
var choice:(int)=1
switch (choice):{
    case (1):{lumlan.cprint("Start\n")}
    default:{pass}
}
```

Seul le premier cas correspondant est exécuté.

## 7. Boucles

### while

```lmno
addm //lumlan//
lumlan.init()
var i:(int)=0
while (i<5):{
    lumlan.cprint("\f{i}\n")
    i++
}
```

### for

```lmno
addm //lumlan//
lumlan.init()
for (i:(int)=0,i<5,i++):{
    lumlan.cprint("\f{i}\n")
}
```

### Parcourir une collection

```lmno
addm //lumlan//
lumlan.init()
for (item:(any) in [1,2,3]):{
    lumlan.cprint("\f{item}\n")
}
```

`break:<"while">` et `continue:<"while">` ciblent la boucle `while` englobante la plus proche. Pour une boucle `for`, utilise `break:<"for">` et `continue:<"for">`. `pass` ne prend pas de cible.

## 8. Fonctions

```lmno
addm //lumlan//
lumlan.init()
lumlan.defin(name:(string)="double",[n:(int)],return:(int)):{
    return n*2
}
var result:(int)=function("double",[21])
lumlan.cprint("\f{result}\n")
```

Pour une fonction sans résultat, déclare `return:(VOID)`. Les fonctions nommées sont appelées avec `function("nom",[arguments])`. Les constructeurs, méthodes et fonctions anonymes peuvent utiliser des appels directs.

## 9. Collections et chaînes

```lmno
addm //lumlan//
lumlan.init()
var items:(lst)=[3,1,2]
items.append(4)
items.sort()
items.reverse()
var words="  Hello  ".trim().lower()
lumlan.cprint("\f{words}\n")
```

Les listes prennent notamment en charge `append`, `pop`, `insert`, `sort`, `reverse`, `clear`, `del`. Les dictionnaires proposent notamment `keys`, `values`, `items`, `add` et `del`. Les chaînes disposent de méthodes telles que `split`, `replace`, `upper`, `lower`, `trim` et `join`. Consulte la référence pour leurs signatures et les règles d’indexation.

## 10. Modules

Lumino distingue le chargement complet et l’accès sélectif.

```lmno
addm //lumlan//
addm //math//
lumlan.init()
var result:(float)=from #math# use {function("sqrt",[25])}
lumlan.cprint("\f{result}\n")
```

Avec le chargement complet :

```lmno
addm //math//
math.init()
assert(math.sqrt(36)==6)
```

| Module | Rôle |
|---|---|
| `lumlan` | Fonctions fondamentales et console |
| `random` | Nombres aléatoires et choix |
| `math` | Mathématiques |
| `time` | Temps, dates et chronométrage |
| `filemgr` | Fichiers, dossiers, chemins et données binaires |

Les modules personnalisés peuvent être placés à côté du programme principal ou dans son dossier `modules/`. Un alias se déclare avec `addm //myutils// as //m//`. L’accès sélectif utilise une portée temporaire si le module n’a pas déjà été initialisé ; les objets conservés et les bibliothèques Python peuvent rester en mémoire.

Pour les fonctions de fichiers, consulte [FILEMGR.md](https://github.com/JJCookieLabs/LuminoLanguage/blob/main/FILEMGR.md).

## 11. Classes (expérimental)

```lmno
addm //lumlan//
lumlan.init()
lumlan.class(name:(string)="Counter"):{
    var value:(int)=0
    lumlan.defin("init",[start:(int)],VOID):{self.value=start}
    lumlan.defin("increment",[],VOID):{self.value++}
}
var counter:(Counter)=Counter(10)
counter.increment()
lumlan.cprint("\f{counter.value}\n")
```

Chaque instance possède ses propres champs. `init` est le constructeur facultatif et `self` désigne l’instance. L’héritage simple est pris en charge expérimentalement ; l’héritage multiple et `super` ne sont pas disponibles.

## 12. Gestion des erreurs

```lmno
try:{raise("example")} except ():{pass} finally:{pass}
```

`assert` permet de vérifier une condition. `exit(0)` termine le programme.

## 13. Premier projet : le nombre mystère

Crée `guessing_game.lmno` :

```lmno
addm //lumlan//
addm //random//
lumlan.init()
var answer:(int)=from #random# use {function("randint",[0,100])}
var guess:(int)
var attempts:(int)=0
while (TRUE):{
    lumlan.cprint("Enter your guess: ")
    lumlan.cscan(guess)
    attempts += 1
    if (guess < answer):{
        lumlan.cprint("Too low!\n")
    }else (if (guess > answer)):{
        lumlan.cprint("Too high!\n")
    }else():{
        lumlan.cprint("Correct!\n")
        break:<"while">
    }
}
lumlan.cprint("You guessed the number in \f{attempts} attempts.\n")
```

Le programme choisit un entier aléatoire entre 0 et 100, demande des propositions, donne un indice et compte les tentatives jusqu’à la bonne réponse. Il combine les principales notions de ce guide.

## 14. Commandes utiles

| Commande | Action |
|---|---|
| `python lumino.py` | Console interactive |
| `python lumino.py main.lmno` | Exécuter un programme |
| `python lumino.py main.lmno --check` | Vérifier la syntaxe |
| `python lumino.py new myproject` | Créer un projet |
| `python lumino.py docs` | Afficher la référence |
| `python lumino.py --version` | Afficher la version |
| `python -m unittest discover -s tests -v` | Exécuter les tests du dépôt |

## 15. Erreurs fréquentes et limitations

- Utiliser `lst`, et non `list` comme type.
- Initialiser `lumlan` avant ses opérations fondamentales.
- Ne pas lire une variable non initialisée.
- Ne pas remplacer `/%` par `//`.
- Respecter les majuscules des opérateurs logiques et bit à bit.
- Ne pas utiliser `range()`, les expressions ternaires, `repeat` ou `do while`.
- Les modules graphiques, web et jeu annoncés, le gestionnaire de paquets, le débogueur, les générateurs, l’asynchronisme et la compilation native du code Lumino ne sont pas encore implémentés dans la référence 2.1.

## 16. Pour aller plus loin

Essaie de créer une calculatrice, un morpion, un gestionnaire de fichiers ou un générateur de texte N-grammes. Pour signaler une erreur, indique la version du runtime, le programme minimal et le message d’erreur.

Ce guide s’appuie sur la référence Lumino 2.1 et les exemples du projet. Les extraits pédagogiques n’ont pas été exécutés pour cette édition du guide ; la référence et le runtime de la version utilisée restent les sources de vérité.

---

**Lumino — Write. Run. Create.**  
JJCookieLabs
