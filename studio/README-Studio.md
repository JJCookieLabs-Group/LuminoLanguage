# Lumino Studio 2.0 Classic — Windows x64 portable

Éditeur natif C++17 / Win32 / RichEdit. Interface classique claire : menus,
zone de code blanche sans barre d'outils, police Consolas, coloration Lumino,
indication ligne/colonne et Shell dans une fenêtre indépendante.
Le runtime Lumino 2.5.0-rc5 (C++23 natif) et LPM 0.2.0-dev1 sont compilés à partir de la branche native RC5, avec l'éditeur.
Les exécutables, DLL et packages internes sont installés ensemble dans `dist/`.
Le fichier runtime-version.txt indique la version affichée par Studio.

## Démarrage

1. Compiler avec `compile.bat` à la racine du dépôt (MSYS2 UCRT64).
2. Lancer `dist/LuminoStudio.exe` ou `dist/Launch.bat`.
3. Ouvrir ou créer un fichier .lmno. F5 l'exécute dans Lumino Shell.

Conserver les DLL, lumino.exe, lpm.exe et packages/int avec l'application.
LUMINO_HOME et PATH sont réglés pour les processus lancés par l'éditeur.
Les packages externes s'installent dans packages/ext de cette distribution.

## Icônes LLE et fichiers .lmno

L'exécutable et les fenêtres utilisent le logo LLE fourni.
Pour enregistrer l'icône de fichier .lmno avec le choix « Ouvrir avec »
de Lumino Studio, exécuter volontairement depuis `dist/` :

```powershell
.\Register-LuminoFile.ps1
```

Puis choisir Lumino Studio pour les fichiers .lmno via « Ouvrir avec ».
L'icône de fichier dépend de l'application par défaut dans Windows. Le script
n'impose pas de nouvelle application par défaut, ne modifie pas VS Code et
ne nécessite pas de privilèges administrateur. Pour retirer l'enregistrement
de cette copie, lancer `.\Register-LuminoFile.ps1 -Remove`.

## Raccourcis

- Ctrl+N, Ctrl+O, Ctrl+S, Ctrl+Shift+S : fichiers.
- Ctrl+F : recherche avec une boîte de dialogue.
- F4 : vérifier la syntaxe ; F5 : exécuter ; F6 : arrêter.
- Ctrl++ / Ctrl+- : zoom du texte.
- Tab : quatre espaces ; Entrée : indentation automatique.
- Glisser-déposer un fichier .lmno sur l'éditeur pour l'ouvrir.

## Shell

Run > Start interactive session démarre le véritable REPL du runtime.
La fenêtre Shell affiche stdout et stderr. Saisir une commande ou une réponse
dans Input puis appuyer sur Entrée. Session > Close input (EOF) ferme stdin.
F6 arrête le processus ; fermer la fenêtre Shell la masque uniquement.
Window > Show Lumino Shell permet de l'afficher de nouveau.
Un seul processus est exécuté à la fois dans cette fenêtre. Pour les
programmes nécessitant un vrai terminal Windows ou un contrôle du curseur,
utiliser Run > Native Lumino console. Run > LPM terminal ouvre cmd.exe dans
le dossier portable ; par exemple, taper `lpm list --int`.

## Détails

Fichiers UTF-8 (y compris les chemins Unicode), extensions `.lmno` sans distinction de casse, sauvegarde LF par fichier temporaire puis remplacement, confirmation avant de perdre les changements,
coloration lexicale (pas un débogueur), un seul document à la fois. La
coloration s'interrompt au-delà de 180 000 unités UTF-16 ou 20 000 spans,
et la taille du fichier UTF-8 est limitée à 2 Mio en lecture et en écriture. Sortie capturée jusqu'à 2 Mio ; le code de sortie reste visible après dépassement.
Les programmes et les packages Lumino s'exécutent avec vos droits : ne lancer
que du code de confiance. Pas de dépendance à Python, LGUI ni un navigateur.

## Compiler les sources

Le build CMake compile l'éditeur C++17 avec le runtime C++23 sous Windows.
Depuis PowerShell à la racine du dépôt : `cmd /c compile.bat`.
 `LuminoStudio.exe --self-test`
vérifie les deux fenêtres, la coloration, la sauvegarde, la vérification
syntaxique, l'exécution et l'entrée du REPL. Il couvre également les chemins Unicode et `.LmNo`, les échecs de sauvegarde sans écrasement, le plafond de sortie, F6 et EOF.

Les SDK et références de la version 2.4.56 ont été retirés afin de ne pas
les confondre avec ceux de la nouvelle version.
