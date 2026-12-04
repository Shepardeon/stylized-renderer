---
project: stylized-renderer
domain: graphics-programming
profile: ~/.claude/learning/graphics-programming/profile.md
created: 2026-11-30
updated: 2026-12-04
current_milestone: 1
---

# Roadmap — stylized-renderer

**Pitch :** un petit renderer OpenGL 4.6 maîtrisé de bout en bout, qui charge un modèle glTF, l'éclaire en Blinn-Phong, puis le fait passer dans une chaîne de post-process stylisé dont l'effet phare est le filtre de Kuwahara.
**Moment wow final :** la même scène bascule en direct (ImGui) entre rendu normal, effet « peinture » Kuwahara et autres styles, réglage par réglage.

**Budget :** ~4 h/semaine (≈ 2 sessions) · total estimé 16–19 sessions (≈ 8–9,5 semaines, dépassement de l'horizon 1–2 mois accepté).

## Vue d'ensemble
| # | Jalon | Livrable | Estimation | Statut |
|---|---|---|---|---|
| 1 | Walking skeleton | Fenêtre + triangle, shaders depuis fichiers, debug callback, capture RenderDoc | 2 sessions | en-cours |
| 2 | Boucle d'itération | Hot-reload GLSL + sliders ImGui pilotant des uniforms | 1–2 sessions | à-faire |
| 3 | Passer en 3D ⚠️ | Cube avec depth test et caméra orbitale | 3 sessions | à-faire |
| 4 | Modèle glTF éclairé ⚠️ | Modèle glTF texturé en Blinn-Phong, lumière réglable | 3–4 sessions | à-faire |
| 5 | Rendu offscreen & post-process | Scène dans un FBO + chaîne d'effets simples activables | 2–3 sessions | à-faire |
| 6 | Kuwahara ⚠️ | Kuwahara de base puis généralisé, réglable, temps GPU affiché | 3 sessions | à-faire |
| 7 | Moment wow : styles & polish | Bascule live entre styles (normal, Kuwahara, outline, grading) + presets | 2 sessions | à-faire |

⚠️ = marche haute (la difficulté monte nettement).

---

## Jalon 1 — Walking skeleton
- **Statut :** en-cours   <!-- à-faire | en-cours | terminé -->
- **Objectif :** avoir une toolchain CMake + MSVC propre et la plus petite boucle de rendu OpenGL 4.6 qui affiche quelque chose.
- **Concepts introduits :** setup CMake/MSVC + `FetchContent` ; pipeline minimal en DSA (buffer → VAO → shader program) ; debug output OpenGL.
- **Livrable démontrable :** une fenêtre GLFW affiche un triangle coloré ; les shaders sont lus depuis `shaders/` ; une capture RenderDoc de la frame est ouverte et lisible.
- **Définition de « fini » :**
  - Le projet se configure et compile depuis VS Code (CMake Tools + `CMakePresets.json`), avec le CMake et la toolchain MSVC fournis par Visual Studio 2026 — pas MSYS2.
  - Le triangle s'affiche ; modifier la couleur dans le `.frag` puis relancer change le rendu.
  - Une erreur GL volontaire est remontée par le debug callback dans la console.
  - Dans RenderDoc, on retrouve le draw call, les vertex inputs et la sortie du vertex shader.
- **Estimation :** 2 sessions
- **Dépend de :** —

### Tâches
<!-- Format : - [ ] tâche · - [~] tâche → [guide 001](guides/001-slug.md) (en cours) · - [x] tâche → [guide 001](guides/001-slug.md) -->
- [x] Créer le projet CMake (MSVC) avec GLFW et glad (GL 4.6 core) via `FetchContent`, ouvrir une fenêtre qui s'efface en couleur → [guide 001](guides/001-cmake-glfw-glad-fenetre.md)
- [x] Brancher `glDebugMessageCallback` (contexte debug) et vérifier qu'une erreur provoquée volontairement remonte → [guide 002](guides/002-debug-callback.md)
- [x] Afficher un triangle avec un VBO + VAO en DSA et des shaders lus depuis des fichiers → [guide 003](guides/003-triangle-vbo-vao-dsa.md)
- [ ] Installer RenderDoc, capturer la frame et inspecter le pipeline du triangle

---

## Jalon 2 — Boucle d'itération
- **Statut :** à-faire
- **Objectif :** rendre l'expérimentation rapide avant les jalons difficiles : shaders rechargés à chaud et paramètres réglables à l'écran.
- **Concepts introduits :** uniforms ; cycle de vie d'un shader program et gestion des erreurs de compilation/link ; GUI en immediate mode (Dear ImGui).
- **Livrable démontrable :** on modifie et sauvegarde un `.frag`, le triangle change sans relancer ; un slider ImGui pilote une couleur et une uniform `time` anime le triangle.
- **Définition de « fini » :**
  - Une erreur de compilation GLSL s'affiche lisiblement et l'ancien program reste actif (pas de crash, pas d'écran noir).
  - Un panneau ImGui expose au moins une couleur et une vitesse d'animation.
- **Estimation :** 1–2 sessions
- **Dépend de :** Jalon 1

### Tâches
- [ ] Extraire une petite structure `Shader` (chargement, compilation, link, logs d'erreur, destruction RAII)
- [ ] Passer des uniforms (`time`, couleur) et animer le triangle
- [ ] Implémenter le hot-reload : détecter la modification des fichiers et recompiler en gardant l'ancien program en cas d'erreur
- [ ] Intégrer Dear ImGui (backends GLFW + OpenGL3) et piloter les uniforms depuis un panneau

---

## Jalon 3 — Passer en 3D ⚠️ marche haute
- **Statut :** à-faire
- **Objectif :** comprendre et maîtriser la chaîne de transformations jusqu'à l'écran.
- **Concepts introduits :** espaces de coordonnées et matrices Model/View/Projection ; coordonnées homogènes et division de perspective (`w`) ; depth buffer.
- **Livrable démontrable :** un cube (faces de couleurs différentes) affiché en perspective, avec depth test, qu'on fait tourner avec une caméra orbitale (drag souris + molette) ; le redimensionnement de la fenêtre garde les bonnes proportions.
- **Définition de « fini » :**
  - Pas de faces arrière visibles à travers les faces avant (depth test correct).
  - Savoir expliquer, sur une capture RenderDoc, la valeur de `gl_Position` d'un sommet et ce que devient `w`.
  - L'aspect ratio reste correct après resize.
- **Estimation :** 3 sessions
- **Dépend de :** Jalon 2

### Tâches
- [ ] Intégrer glm et afficher un cube indexé (index buffer) avec une matrice Model qui le fait tourner
- [ ] Construire View et Projection, activer le depth test, gérer le resize (viewport + aspect)
- [ ] Exercice de compréhension : suivre un sommet de l'espace objet jusqu'aux NDC (calcul à la main + vérification dans RenderDoc)
- [ ] Caméra orbitale : coordonnées sphériques autour d'une cible, drag souris pour tourner et molette pour zoomer (ignorer la souris quand ImGui la capture)

---

## Jalon 4 — Modèle glTF éclairé ⚠️ marche haute
- **Statut :** à-faire
- **Objectif :** afficher un vrai modèle texturé et l'éclairer de façon crédible.
- **Concepts introduits :** vertex layout multi-attributs (position, normale, UV) ; textures + samplers (mipmaps, filtrage) ; normal matrix et éclairage Blinn-Phong dans un espace cohérent.
- **Livrable démontrable :** un modèle glTF d'exemple (ex. *DamagedHelmet*) affiché avec sa texture base color, éclairé par une lumière directionnelle dont la direction et la couleur sont réglables dans ImGui.
- **Définition de « fini » :**
  - Le modèle s'affiche entier, avec les bonnes transformations de nœuds et sans UV inversées.
  - L'éclairage reste cohérent quand on tourne la caméra et quand on change la direction de la lumière.
  - Savoir expliquer pourquoi on transforme les normales avec la normal matrix.
- **Estimation :** 3–4 sessions
- **Dépend de :** Jalon 3

### Tâches
- [ ] Charger un glTF avec cgltf (positions, normales, UV, indices) dans une structure `Mesh` et l'afficher (couleur unie)
- [ ] Charger la texture base color avec stb_image, créer texture + sampler en DSA (mipmaps) et l'appliquer
- [ ] Éclairage diffus (Lambert) avec une lumière directionnelle et la normal matrix ; visualiser les normales en couleur pour déboguer
- [ ] Ajouter ambiant + spéculaire Blinn-Phong, et les réglages de lumière et de matériau dans ImGui
- [ ] Gérer plusieurs primitives/nœuds (transformations hiérarchiques du glTF)

---

## Jalon 5 — Rendu offscreen & post-process
- **Statut :** à-faire
- **Objectif :** passer d'un rendu direct à l'écran à un rendu multi-passes, base de tous les effets stylisés.
- **Concepts introduits :** framebuffers et attachments (couleur, depth, normales) ; passe plein écran (fullscreen triangle) ; ping-pong entre passes de post-process.
- **Livrable démontrable :** la scène est rendue dans un FBO puis affichée par une passe plein écran ; une petite chaîne d'effets (niveaux de gris, box blur) est activable et réordonnable dans ImGui ; les attachments (couleur, depth, normales) sont visualisables.
- **Définition de « fini » :**
  - Rendu identique au jalon 4 quand aucun effet n'est actif.
  - Plusieurs effets se chaînent correctement ; le resize recrée les attachments.
  - Dans RenderDoc, on identifie chaque passe et ses textures d'entrée/sortie.
- **Estimation :** 2–3 sessions
- **Dépend de :** Jalon 4

### Tâches
- [ ] Créer un FBO (couleur + depth) en DSA, y rendre la scène et l'afficher via un fullscreen triangle
- [ ] Ajouter un attachment de normales (MRT) et un mode de debug pour afficher couleur / depth linéarisée / normales
- [ ] Écrire deux effets simples (niveaux de gris, box blur) en passes plein écran
- [ ] Organiser une chaîne de post-process en ping-pong, avec activation et ordre réglables dans ImGui

---

## Jalon 6 — Kuwahara ⚠️ marche haute
- **Statut :** à-faire
- **Objectif :** implémenter l'effet phare, de la version de base à la version généralisée, et en mesurer le coût.
- **Concepts introduits :** filtres par voisinage ; moyenne/variance par région ; pondération gaussienne par secteurs ; mesure de perf GPU (timer queries).
- **Livrable démontrable :** effet « peinture » Kuwahara appliqué à la scène, avec bascule base ↔ généralisé, rayon et netteté réglables, et temps GPU de la passe affiché dans ImGui.
- **Définition de « fini » :**
  - Le Kuwahara de base produit les aplats caractéristiques sans artefacts de bord d'image.
  - Le généralisé réduit visiblement les artefacts en blocs du filtre de base.
  - Le temps GPU est mesuré et comparé entre les deux versions pour 2–3 rayons.
- **Estimation :** 3 sessions
- **Dépend de :** Jalon 5

### Tâches
- [ ] Kuwahara de base : 4 quadrants, moyenne et variance, choix de la région la moins variante
- [ ] Mesurer le temps GPU d'une passe avec des timer queries et l'afficher dans ImGui
- [ ] Kuwahara généralisé : N secteurs avec pondération gaussienne et paramètre de netteté
- [ ] Comparer qualité et coût (rayon, nombre de secteurs) et choisir des réglages par défaut

---

## Jalon 7 — Moment wow : styles & polish
- **Statut :** à-faire
- **Objectif :** compléter la palette de styles et rendre la démo agréable à montrer.
- **Concepts introduits :** détection de contours sur depth/normales (Sobel) ; color grading (courbes ou LUT).
- **Livrable démontrable :** depuis ImGui, on bascule en direct entre rendu normal, Kuwahara, outline et color grading, combinables, avec quelques presets nommés.
- **Définition de « fini » :**
  - Les contours suivent les silhouettes et les arêtes vives, sans bruit sur les surfaces planes.
  - Au moins 3 presets donnent des looks clairement différents.
- **Estimation :** 2 sessions
- **Dépend de :** Jalon 6

### Tâches
- [ ] Outline : Sobel sur depth et normales, épaisseur, seuil et couleur réglables
- [ ] Color grading : exposition, contraste, saturation, ou une LUT
- [ ] Système de presets (combinaison d'effets + paramètres) sélectionnables dans ImGui
- [ ] Polish de la démo : choix du modèle, cadrage, captures avant/après

---

## Extensions (hors périmètre pour l'instant)
- Kuwahara anisotrope (structure tensor)
- Dithering / quantification de palette à la Acerola
- Ombres (shadow mapping)
- PBR (metallic-roughness glTF)
- Suite naturelle : projet *Grass Field* (compute shaders, instancing, indirect draw)

## Journal
- 2026-11-30 — Roadmap créée (7 jalons, 16–19 sessions ; dépassement de l'horizon 1–2 mois accepté).
- 2026-11-30 — Guide 001 ouvert (projet CMake + GLFW + glad, fenêtre).
- 2026-11-30 — Éditeur = VS Code + CMake Tools (pas l'IDE Visual Studio) : guide 001 et définition de « fini » du jalon 1 révisés.
- 2026-11-30 — Niveau de guidage passé à « direct » (référence commentée pour l'outillage, séquence d'appels explicite pour le code GL) ; guide 001 réécrit en conséquence.
- 2026-12-01 — Guide 001 terminé (debrief : toolchain MSVC validée, fenêtre cornflower blue, RAII `GlfwContext`).
- 2026-12-01 — Guide 002 ouvert (contexte debug + `glDebugMessageCallback`, module `GlDebug` séparé de `GlfwContext`).
- 2026-12-01 — Guide 002 terminé avec réserves (debug output opérationnel ; `__debugbreak` à conditionner à la présence d'un debugger).
- 2026-12-02 — Guide 003 ouvert (triangle coloré : VBO + VAO en DSA, shaders lus depuis `shaders/` via la macro `SHADER_DIR`).
- 2026-12-02 — Décisions guide 003 : chemin des shaders via `SHADER_DIR` injecté par CMake ; `__debugbreak` gardé sans `IsDebuggerPresent()` (le build Debug se lance toujours sous debugger), réserve du guide 002 close par choix.
- 2026-12-04 — Guide 003 terminé avec réserves (triangle RGB en DSA, shaders via `SHADER_DIR` ; à consolider : stride par binding point, pointeur glad ≠ contexte courant).
