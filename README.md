# UltimateCreator

Application Qt6 cross-platform (Linux & Windows).

## Prérequis

- **Qt 6** avec les modules `core`, `gui`, `widgets`
- **qmake** (inclus avec Qt)
- Un compilateur C++17 : `g++` sur Linux, `MinGW` ou `MSVC` sur Windows

---

## Compilation

Le Makefile est généré automatiquement par `qmake` — ne pas en inclure un fait à la main.

### Linux

```bash
cd UltimateCreator
qmake UltimateCreator.pro
make
```

### Windows (Qt avec MinGW)

Ouvrir le **Qt MinGW Command Prompt** (installé avec Qt), puis :

```cmd
cd UltimateCreator
qmake UltimateCreator.pro
mingw32-make
```

### Windows (Qt avec MSVC)

Ouvrir le **Developer Command Prompt for VS**, puis :

```cmd
cd UltimateCreator
qmake UltimateCreator.pro
nmake
```

---

## Lancement

### Linux

```bash
./UltimateCreator
```

### Windows

```cmd
UltimateCreator.exe
```

> **Note Windows** : si l'exécutable ne démarre pas, copier les DLL Qt nécessaires
> (`Qt6Core.dll`, `Qt6Gui.dll`, `Qt6Widgets.dll`) dans le même dossier,
> ou utiliser `windeployqt UltimateCreator.exe` pour les déployer automatiquement.
