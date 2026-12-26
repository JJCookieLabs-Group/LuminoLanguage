# Apprendre à programmer en Lumino 2.3-dev1

> Guide pratique en français — **Lumino 2.3-dev1 (Native Engine)**, par JJCookieLabs.
>
> Cette version expérimentale utilise un interpréteur **C++17 natif**, sans Python à l'exécution. Il ne faut pas confondre sa syntaxe avec celle de Lumino 2.1/2.2 : **les arguments des fonctions nommées sont des tuples**.

## Sommaire

1. Installer et lancer Lumino
2. Premier programme
3. Syntaxe, commentaires et affichage
4. Variables et types
5. Calculs et opérateurs
6. Conditions et boucles
7. Fonctions et tuples d'arguments
8. Collections et chaînes
9. Modules standard
10. Fichiers et répertoires
11. Classes et objets
12. Exceptions et contrôles
13. Le jeu du nombre mystère
14. Console interactive et outils
15. LPM : gestionnaire de paquets
16. Limitations et ressources

## 1. Installer et lancer Lumino

La branche de développement est [native-2.3](https://github.com/JJCookieLabs-Group/LuminoLanguage/tree/native-2.3).

### Compiler sous Windows avec MSYS2 UCRT64

Dans le terminal **MSYS2 UCRT64**, installe les outils :

~~~bash
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-binutils mingw-w64-ucrt-x86_64-boost
~~~

Puis, dans PowerShell, à la racine du projet :

~~~powershell
.\compile.bat
.\dist\lumino.exe --version
.\dist\lumino.exe examples\test.lmno
~~~

La compilation nécessite des outils C++, mais l'exécutable natif obtenu **n'exécute pas de Python**.

### Compiler sous Linux

Avec CMake et un compilateur C++17 installés :

~~~bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
cmake --install build --prefix dist
~~~

La commande d'exécution peut ensuite être adaptée au chemin de l'exécutable compilé.

## 2. Premier programme

Crée un fichier nommé \`hello.lmno\` :

~~~lmno
addm //lumlan//
lumlan.init()
lumlan.cprint("Hello World!\n")
~~~

Pour l'exécuter sous Windows :

~~~powershell
.\dist\lumino.exe hello.lmno
~~~

- \`addm //lumlan//\` enregistre le module principal.
- \`lumlan.init()\` initialise ses fonctions.
- \`lumlan.cprint(...)\` affiche le texte.
- \`\n\` effectue un retour à la ligne : \`cprint\` ne le fait pas automatiquement.

## 3. Syntaxe, commentaires et affichage

Les instructions peuvent être séparées par une nouvelle ligne ou par \`;\`. Les blocs s'écrivent \`:{ ... }\`.

~~~lmno
^ Ceci est un commentaire. ^
addm //lumlan//
lumlan.init()
lumlan.cprint("Premiere ligne\n")
lumlan.cprint("Deuxieme ligne\n")
~~~

Pour intégrer une expression dans une chaîne, utilise \`\f{expression}\` :

~~~lmno
var score:(int)=42
lumlan.cprint("Score : \f{score}, double : \f{score*2}\n")
~~~

Pour afficher littéralement \`\f{score}\`, échappe le \`\\\` : \`"\\f{score}"\`.

## 4. Variables et types

~~~lmno
var age:(int)=12
var pi:(float)=3.14
var active:(bool)=TRUE
var title:(string)="Lumino"
var inferred=25
var dynamic:(any)=FALSE
var limit:(const int)=100
var temporary(tmp int)=1
~~~

Une variable sans type explicite peut inférer son type à partir de sa valeur. Une variable typée mais non initialisée ne doit pas être lue.

| Type | Description |
|---|---|
| \`int\` | Entier de précision arbitraire |
| \`float\` | Nombre à virgule flottante |
| \`bool\` | Booléen (\`TRUE\`, \`FALSE\`) |
| \`string\` / \`str\` | Texte |
| \`char\` | Caractère |
| \`byte\` / \`bytes\` | Octet / séquence d'octets |
| \`lst\` | Liste |
| \`tuple\` | Tuple |
| \`dct\` | Dictionnaire |
| \`set\` | Ensemble |
| \`complex\` | Complexe (fonctionnalités encore limitées) |
| \`any\` | Valeur dynamique |
| \`void\` | Type sans valeur |

Les littéraux spéciaux sont \`TRUE\`, \`FALSE\` et \`VOID\`.

Les modificateurs incluent \`const\` (pas de réaffectation), \`tmp\` (durée de vie liée à la portée) et \`global\` (portée du module). \`long\` et \`list\` ne sont pas des types Lumino.

## 5. Calculs et opérateurs

~~~lmno
var x:(int)=10
var y:(int)=3
var sum=x+y
var product=x*y
var quotient=x/y
var whole=x/%y
var remainder=x%y
var power=x**y
x++
y+=2
~~~

| Catégorie | Opérateurs |
|---|---|
| Arithmétique | \`+\`, \`-\`, \`*\`, \`/\`, \`/%\`, \`%\`, \`**\` |
| Comparaison | \`==\`, \`!=\`, \`<\`, \`>\`, \`<=\`, \`>=\` |
| Logique | \`AND\`, \`OR\`, \`NOT\` (ou \`!\`) |
| Binaire | \`BAND\`, \`BOR\`, \`XOR\`, \`BNOT\`, \`LSHIFT\`, \`RSHIFT\` |
| Modification | \`++\`, \`--\`, \`+=\`, \`-=\` (selon les types) |

La division entière s'écrit **\`/%\`**, pas \`//\`, qui est réservé à la notation des modules.

## 6. Conditions et boucles

### Conditions

~~~lmno
var score:(int)=75
if (score>=90):{
    lumlan.cprint("Excellent\n")
}else (if (score>=50)):{
    lumlan.cprint("Reussi\n")
}else():{
    lumlan.cprint("A revoir\n")
}
~~~

### Boucle \`while\`

~~~lmno
var n:(int)=0
while (n<3):{
    lumlan.cprint(n,"\n")
    n++
}
~~~

### Boucle \`for\`

~~~lmno
for (i:(int)=0,i<5,i++):{
    lumlan.cprint(i,"\n")
}
~~~

Pour sortir d'une boucle, utilise un contrôle ciblé :

~~~lmno
while (TRUE):{
    break:<"while">
}
~~~

\`continue:<"while">\` et \`break:<"for">\` existent également pour les boucles adaptées.

## 7. Fonctions et tuples d'arguments

**Changement essentiel de Lumino 2.3 : les fonctions nommées reçoivent un tuple d'arguments, et non une liste.**

~~~lmno
lumlan.defin(name:(string)="square",(x:(int)),return:(int)):{
    return x**2
}
var result:(int)=function("square",(5,))
lumlan.cprint(result,"\n")
~~~

Autre forme attestée dans les exemples du dépôt :

~~~lmno
lumlan.defin("sum",(x:(int),y:(int)),int):{
    return x+y
}
var total:(int)=function("sum",(2,3))
~~~

### Attention au tuple singleton

| Syntaxe | Sens |
|---|---|
| \`()\` | Tuple vide |
| \`(5,)\` | Tuple à un élément |
| \`(2,3)\` | Tuple à deux éléments |
| \`(5)\` | Simple expression entre parenthèses |

Une fonction sans valeur renvoyée peut déclarer \`return:(VOID)\` ou \`return\` dans son en-tête. Des fonctions récursives, des paramètres par défaut et des lambdas existent dans la version native.

## 8. Collections et chaînes

~~~lmno
var numbers:(lst)=[3,1,2]
numbers.sort()
numbers.append(4)
lumlan.cprint(numbers[0],"\n")
var name:(string)="  LUMINO  "
lumlan.cprint(name.trim().lower(),"\n")
var position:(tuple)=(10,20)
var one:(tuple)=(5,)
var properties:(dct)={"name":"Lumino"}
var unique:(set)=set([1,1,2])
~~~

Les listes sont modifiables. Les tuples regroupent plusieurs valeurs. Les dictionnaires associent des clés à des valeurs. Pour un parcours des fonctions et méthodes disponibles, consulte les exemples de référence.

## 9. Modules standard

La version native inclut cinq modules :

| Module | Usage |
|---|---|
| \`lumlan\` | Console et structures du langage |
| \`math\` | Mathématiques |
| \`random\` | Nombres aléatoires |
| \`time\` | Dates et heures |
| \`filemgr\` | Gestion des fichiers |

### Chargement complet

~~~lmno
addm //math//
math.init()
var value:(float)=math.sqrt(36)
~~~

### Chargement sélectif

~~~lmno
addm //math// as //m//
var value:(float)=from #m# use {function("sqrt",(25,))}
var pi:(float)=from #m# use {pi}
~~~

\`addm\` enregistre le module. \`.init()\` initialise ses membres dans un état conservé. Un import \`from ... use\` peut charger sélectivement un membre sans initialisation générale.

Les modules personnalisés peuvent être placés près du programme ou dans un dossier \`modules/\`. Les instructions exécutables de haut niveau d'un module personnalisé peuvent nécessiter \`.init()\`.

## 10. Fichiers et répertoires

~~~lmno
addm //lumlan//
addm //filemgr//
lumlan.init()
filemgr.init()
filemgr.write("hello.txt","Hello from Lumino!\n")
var content:(string)=filemgr.read("hello.txt")
lumlan.cprint(content)
~~~

Quelques fonctions parmi les **34 opérations** du module : \`exists\`, \`read\`, \`write\`, \`append\`, \`create\`, \`delete\`, \`copy\`, \`move\`, \`rename\`, \`mkdir\`, \`rmdir\`, \`listdir\`, \`isfile\`, \`isdir\`, \`join\`, \`glob\`, \`readbytes\` et \`writebytes\`.

⚠️ \`write\` remplace le contenu existant. Les opérations sur les fichiers utilisent les autorisations de l'utilisateur : l'interpréteur n'est **pas un bac à sable de sécurité**.

Voir [docs/packages/FILEMGR.md](docs/packages/FILEMGR.md).

## 11. Classes et objets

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
    lumlan.defin("get",(),int):{
        return self.value
    }
}

var counter:(Counter)=Counter(10)
counter.increment()
lumlan.cprint(counter.get(),"\n")
~~~

Les classes natives prennent en charge les instances, les méthodes, les constructeurs et l'héritage simple. Consulte [examples/classes.lmno](examples/classes.lmno) pour un exemple de classe dérivée.

## 12. Exceptions et contrôles

~~~lmno
try:{
    raise("An example error")
}except ():{
    lumlan.cprint("Error caught\n")
}finally:{
    lumlan.cprint("Finished\n")
}
~~~

Le langage propose aussi \`assert\`, \`switch\`, \`case\`, \`default\`, \`enum\` et \`pass\`.

~~~lmno
switch (2):{
    case (1):{lumlan.cprint("One\n")}
    case (2):{lumlan.cprint("Two\n")}
    default:{pass}
}
~~~

## 13. Projet pratique : le nombre mystère

Un programme pour s'entraîner avec les variables, la saisie, le hasard, les conditions, les boucles et les tuples.

~~~lmno
addm //lumlan//
addm //random//
lumlan.init()
random.init()

var answer:(int)=from #random# use {function("randint",(0,100))}
var guess:(int)=-1
var attempts:(int)=0

while (guess!=answer):{
    lumlan.cprint("Enter a number: ")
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
lumlan.cprint("You guessed the number in \f{attempts} attempts.\n")
~~~

Enregistre ce programme sous \`guessing_game.lmno\`, puis exécute-le. Le dépôt fournit également une version de référence dans [examples/guess.lmno](examples/guess.lmno).

## 14. Console interactive et commandes

~~~text
lumino
lumino --version
lumino hello.lmno
lumino run hello.lmno
lumino check hello.lmno
lumino hello.lmno --check
lumino new MonProjet
lumino docs
~~~

Sans fichier, Lumino ouvre une console interactive (REPL). La commande \`check\` vérifie le code sans exécuter le programme. La commande \`docs\` peut nécessiter la présence de \`LANGUAGE.md\` à côté de l'exécutable.

## 15. LPM — Lumino Package Manager

**LPM 0.1.0-dev1** est un gestionnaire de paquets natif C++17, également expérimental.

~~~powershell
.\lpm.exe --version
.\lpm.exe init myModule
.\lpm.exe search
.\lpm.exe list
.\lpm.exe verify
~~~

Pour construire un paquet, entre dans le dossier généré par \`lpm init\`, édite son manifeste et lance \`lpm build\`.

Pour tester un registre local :

~~~powershell
$env:LPM_REGISTRY = 'C:\path\to\LuminoPackageRegistry'
.\lpm.exe search
.\lpm.exe install lumGreeting
.\lpm.exe list
~~~

Le registre distant prévu n'est pas nécessairement publié. LPM sait aussi installer un fichier \`.lmpkg\`, mais cette préversion n'utilise **pas** des archives ZIP pour le format \`.lmpkg\`. Consulte [LPM.md](LPM.md) pour le schéma, la vérification SHA-256 et les limites de sécurité.

## 16. Limitations de Lumino 2.3-dev1

Cette version est une **préversion de développement**, pas encore un remplacement complet de Lumino 2.2.

- \`lumWebsite\`, les serveurs HTTP, les clients API et les callbacks du navigateur ne sont **pas portés**.
- Les arguments nommés généraux lors des appels et les blocs de composants 2.2 ne sont pas implémentés.
- Unicode et certains chemins Windows peuvent avoir des différences de comportement ; privilégie les fichiers UTF-8 et des chemins simples.
- Les résultats aléatoires, les complexes, le formatage flottant et certaines erreurs mathématiques peuvent différer de la version Python.
- Les modules natifs ne sont pas déchargés physiquement de l'exécutable.
- L'intégration native de l'extension VS Code n'est pas encore livrée.
- Aucune comparaison de vitesse mesurée ne figure dans les documents examinés.

Le dépôt mentionne des tests natifs réalisés sur Linux, mais la documentation du workflow Windows indique que sa validation spécifique est encore nécessaire. Les exemples ci-dessus sont tirés ou adaptés des sources de la branche \`native-2.3\` ; ce guide ne constitue pas un rapport d'exécution de tests.

---

## Sources officielles

- [README — Native Engine](README.md)
- [Référence du langage](LANGUAGE.md)
- [Compatibilité du moteur natif](NATIVE.md)
- [Gestionnaire de paquets LPM](LPM.md)
- [Gestion des fichiers](docs/packages/FILEMGR.md)
- [Exemples Lumino](examples/)

**Lumino — Write. Run. Create.**
