/* =========================================================
 *  game.h — En-tête principal du jeu "Silent Forest"
 *
 *  Ce fichier contient UNIQUEMENT :
 *    - Les includes des bibliothèques nécessaires
 *    - Les définitions de structures (types de données)
 *    - Les déclarations (prototypes) de toutes les fonctions
 *
 *  IMPORTANT : Toutes les constantes (#define) ont été
 *  déplacées dans game.c pour garder cet en-tête propre.
 * ========================================================= */

#ifndef GAME_H   /* Garde d'inclusion : évite les inclusions multiples */
#define GAME_H

/* --- Bibliothèques externes --- */
#include <SDL2/SDL.h>          /* Fenêtre, rendu, événements, timer      */
#include <SDL2/SDL_mixer.h>    /* Lecture de sons et musique             */
#include <stdio.h>             /* fprintf, stderr                        */
#include <stdlib.h>            /* rand, srand, malloc, free              */
#include <string.h>            /* memset                                 */
#include <math.h>              /* Fonctions mathématiques (non utilisées directement ici) */
#include <time.h>              /* time() pour initialiser le générateur aléatoire */

/* =========================================================
 *  STRUCTURES DE DONNÉES
 *  Chaque structure regroupe les données d'un objet du jeu.
 * ========================================================= */

/**
 * Player — Représente le personnage contrôlé par le joueur.
 *
 * Position et mouvement :
 *   x, y       : position actuelle dans le monde (coordonnées flottantes pour la précision)
 *   prevX/prevY: position du frame précédent (utilisée pour résoudre les collisions)
 *   velY       : vitesse verticale courante (positive = tombe, négative = monte lors du saut)
 *   w, h       : dimensions en pixels du personnage
 *
 * États booléens :
 *   onGround   : 1 si le joueur touche le sol virtuel, 0 sinon
 *   facingRight: 1 = regarde à droite, 0 = regarde à gauche (flip de texture)
 *   isWalking  : 1 si une touche de déplacement est enfoncée
 *   isScreaming: 1 si le joueur est dans un feu (crie)
 *   inFire     : 1 si le joueur chevauche actuellement une zone de feu
 *
 * Audio :
 *   stepTimer  : timestamp SDL du dernier son de pas joué
 */
typedef struct {
    float  x, y;
    float  prevX, prevY;
    float  velY;
    int    w, h;
    int    onGround;
    int    facingRight;
    int    isWalking;
    int    isScreaming;
    int    inFire;
    Uint32 stepTimer;
} Player;

/**
 * StaticObject — Objet inerte du décor (arbre, maison, rocher, mur, voiture).
 *
 *   rect  : position et dimensions dans le monde
 *   active: 1 = doit être affiché et traité, 0 = ignoré
 */
typedef struct {
    SDL_Rect rect;
    int      active;
} StaticObject;

/**
 * Campfire — Feu de camping animé.
 *
 *   rect         : position et dimensions dans le monde
 *   active       : 1 = actif
 *   frame        : indice de la frame d'animation courante (0 à NUM_FIRE_FRAMES-1)
 *   lastFrameTime: timestamp SDL de la dernière mise à jour de frame
 */
typedef struct {
    SDL_Rect rect;
    int      active;
    int      frame;
    Uint32   lastFrameTime;
} Campfire;

/**
 * Minimap — Données de la mini-carte affichée en haut à droite.
 *
 *   bgTexture : texture du fond de la minimap
 *   minimapPos: rectangle de destination à l'écran
 *   playerDot : texture du point représentant le joueur (non utilisé directement)
 *   playerPos : position du point joueur sur la minimap
 *   renderTex : texture off-screen dans laquelle toute la minimap est rendue
 *               avant d'être copiée à l'écran en une seule opération
 */
typedef struct {
    SDL_Texture *bgTexture;
    SDL_Rect     minimapPos;
    SDL_Texture *playerDot;
    SDL_Rect     playerPos;
    SDL_Texture *renderTex;
} Minimap;

/**
 * Star — Étoile tombante (effet visuel d'ambiance).
 *
 *   x, y : position dans le monde (coordonnées flottantes)
 *   speed: vitesse de chute en pixels par frame
 *   size : taille en pixels (1 ou 2), augmentée à l'affichage
 */
typedef struct {
    float x, y;
    float speed;
    int   size;
} Star;

/**
 * GameState — Structure principale regroupant TOUT l'état du jeu.
 *
 * C'est la seule variable globale (déclarée dans main.c) ;
 * toutes les fonctions reçoivent un pointeur vers elle.
 *
 * Sous-groupes :
 *   SDL core   : window, renderer
 *   Audio      : bgMusic, screamSound, stepSound
 *   Caméra     : camera (rectangle dans le monde)
 *   Entités    : player, campfires[], trees[], houses[], rocks[], walls[], car
 *   Minimap    : minimap
 *   Textures   : bgTexture, playerTex, treeTex, houseTex, rockTex,
 *                carTex, wallTex, fireTex[], minimapBgTex, playerDotTex
 *   Contrôle   : running (0 = quitter la boucle)
 *   Effets     : shakeOffsetX/Y, shakeTimer (tremblement lors du feu)
 *   Étoiles    : stars[]
 */
typedef struct {
    /* --- Cœur SDL --- */
    SDL_Window   *window;
    SDL_Renderer *renderer;

    /* --- Audio --- */
    Mix_Music    *bgMusic;       /* Musique de fond en boucle              */
    Mix_Chunk    *screamSound;   /* Cri joué quand le joueur est dans le feu */
    Mix_Chunk    *stepSound;     /* Son de pas joué périodiquement          */

    /* --- Caméra --- */
    SDL_Rect      camera;        /* Fenêtre de vue dans le monde (MAP_W x MAP_H) */

    /* --- Entités du monde --- */
    Player        player;
    Campfire      campfires[6];  /* MAX_CAMPFIRES feux de camping          */
    StaticObject  trees[28];     /* MAX_TREES arbres                       */
    StaticObject  houses[4];     /* MAX_HOUSES maisons                     */
    StaticObject  rocks[12];     /* MAX_ROCKS rochers                      */
    StaticObject  walls[10];     /* MAX_WALLS segments de mur              */
    StaticObject  car;           /* Voiture abandonnée (unique)            */

    /* --- Minimap --- */
    Minimap       minimap;

    /* --- Textures du rendu --- */
    SDL_Texture  *bgTexture;     /* Fond de forêt (MAP_W × MAP_H)          */
    SDL_Texture  *playerTex;     /* Sprite du joueur                       */
    SDL_Texture  *treeTex;       /* Sprite d'arbre                         */
    SDL_Texture  *houseTex;      /* Sprite de maison                       */
    SDL_Texture  *rockTex;       /* Sprite de rocher                       */
    SDL_Texture  *carTex;        /* Sprite de voiture                      */
    SDL_Texture  *wallTex;       /* Sprite de mur (tile vertical)          */
    SDL_Texture  *fireTex[4];    /* 4 frames d'animation du feu            */
    SDL_Texture  *minimapBgTex;  /* Fond de la minimap                     */
    SDL_Texture  *playerDotTex;  /* Point rouge joueur sur minimap         */

    /* --- Contrôle de la boucle --- */
    int           running;       /* 1 = jeu en cours, 0 = arrêter          */

    /* --- Effet de tremblement (shake) --- */
    int           shakeOffsetX;  /* Décalage X courant en pixels           */
    int           shakeOffsetY;  /* Décalage Y courant en pixels           */
    Uint32        shakeTimer;    /* Timestamp du dernier changement d'offset */

    /* --- Étoiles tombantes --- */
    Star          stars[120];    /* MAX_STARS étoiles simultanées          */
} GameState;

/* =========================================================
 *  DÉCLARATIONS DES FONCTIONS (prototypes)
 *  Les définitions se trouvent dans game.c.
 * ========================================================= */

/* --- Initialisation et nettoyage --- */
int  initSDL(GameState *gs);       /* Initialise SDL, crée fenêtre/renderer, charge textures */
void cleanupSDL(GameState *gs);    /* Libère toutes les ressources SDL et audio              */

/* --- Sons --- */
int  loadSounds(GameState *gs);    /* Charge et lance les fichiers audio WAV                 */

/* --- Textures procédurales (générées par code, sans fichiers image) --- */
SDL_Texture *createForestBackground(SDL_Renderer *r);  /* Fond vert sombre avec herbe       */
SDL_Texture *createPlayerTexture(SDL_Renderer *r);     /* Personnage humanoïde simple       */
SDL_Texture *createTreeTexture(SDL_Renderer *r);       /* Arbre avec tronc et feuillage     */
SDL_Texture *createHouseTexture(SDL_Renderer *r);      /* Maison avec toit, porte, fenêtres */
SDL_Texture *createRockTexture(SDL_Renderer *r);       /* Rocher gris en forme irrégulière  */
SDL_Texture *createCarTexture(SDL_Renderer *r);        /* Voiture abandonnée vue de côté    */
SDL_Texture *createWallTexture(SDL_Renderer *r);       /* Mur en briques tuilé verticalement*/
SDL_Texture *createFireFrame(SDL_Renderer *r, int frame); /* Une frame du feu animé (0-3)  */
SDL_Texture *createMinimapBg(SDL_Renderer *r);         /* Fond vert sombre de la minimap    */
SDL_Texture *createPlayerDot(SDL_Renderer *r);         /* Petit carré rouge (point joueur)  */

/* --- Construction du monde --- */
void populateWorld(GameState *gs); /* Place feux, maisons, arbres, rochers, murs, voiture   */
void initMinimap(GameState *gs);   /* Initialise la structure Minimap et sa texture off-screen */

/* --- Logique de jeu (appelées chaque frame) --- */
void handleInput(GameState *gs, SDL_Event *e);  /* Traite quit et touche Échap              */
void updatePlayer(GameState *gs);               /* Déplace le joueur selon les touches      */
void updateCamera(GameState *gs);               /* Centre la caméra sur le joueur           */
void updateCampfires(GameState *gs);            /* Avance les frames d'animation des feux   */
void checkFireCollision(GameState *gs);         /* Déclenche/arrête le cri selon le feu     */
void updateMinimap(GameState *gs);              /* Recalcule la position du joueur sur minimap */
void updateShake(GameState *gs);                /* Met à jour les offsets de tremblement    */
void initStars(GameState *gs);                  /* Initialise les étoiles aléatoirement     */
void updateStars(GameState *gs);                /* Fait tomber les étoiles et les recycle   */

/* --- Collisions --- */
int  rectOverlap(SDL_Rect a, SDL_Rect b);                              /* Test AABB simple   */
void resolveCollision(Player *p, SDL_Rect obs, float prevX, float prevY); /* Repousse le joueur */
void checkAllCollisions(GameState *gs);                                /* Appelle resolveCollision pour tous les obstacles */

/* --- Rendu (appelées dans renderFrame) --- */
void renderBackground(GameState *gs);      /* Copie la portion de fond visible à l'écran  */
void renderStars(GameState *gs);           /* Dessine les étoiles (blanches ou rouges)    */
void renderCampfires(GameState *gs);       /* Dessine halos + sprites de feu              */
void renderStaticObjects(GameState *gs);   /* Dessine voiture, maisons, rochers, murs, arbres */
void renderPlayer(GameState *gs);          /* Dessine le joueur + indicateur de cri       */
void renderMinimap(GameState *gs);         /* Rendu off-screen puis copie à l'écran       */
void renderFrame(GameState *gs);           /* Orchestre tout le rendu d'une frame         */

/* --- Boucle principale --- */
void gameLoop(GameState *gs);              /* Boucle while(running) : update + render + délai */

#endif /* GAME_H */
