/* =========================================================
 *  game.c — Implémentation complète du jeu "Silent Forest"
 *
 *  Ce fichier contient :
 *    1. Les constantes (#define) du jeu (déplacées depuis game.h)
 *    2. Les fonctions utilitaires internes (static)
 *    3. La création procédurale de toutes les textures
 *    4. L'initialisation SDL et du monde
 *    5. La logique : input, physique, collisions, audio
 *    6. Le rendu : fond, étoiles, feux, objets, joueur, minimap
 *    7. La boucle de jeu et le nettoyage
 * ========================================================= */

#include "game.h"   /* Inclut les structures, prototypes et bibliothèques */

/* =========================================================
 *  CONSTANTES DU JEU
 *  (déplacées ici depuis game.h pour que l'en-tête ne
 *   contienne que les types et les prototypes)
 * ========================================================= */

/* --- Dimensions de l'écran (pixels) --- */
#define SCREEN_W        1024
#define SCREEN_H        600

/* --- Dimensions du monde (map complète, plus grande que l'écran) --- */
#define MAP_W           3200
#define MAP_H           2400

/* --- Fréquence d'images cible --- */
#define FPS             60

/* --- Physique du joueur --- */
#define GRAVITY         0.5f       /* Accélération de chute (pixels/frame²) */
#define JUMP_FORCE      (-14.0f)   /* Impulsion initiale du saut (négatif = vers le haut) */
#define MOVE_SPEED      4          /* Vitesse de déplacement horizontal/vertical (px/frame) */

/* --- Dimensions du sprite joueur --- */
#define PLAYER_W        40
#define PLAYER_H        60

/* --- Minimap : échelle et position --- */
#define MINIMAP_SCALE   15                         /* 1 pixel minimap = 15 px monde        */
#define MINIMAP_W       (MAP_W / MINIMAP_SCALE)    /* Largeur minimap en pixels             */
#define MINIMAP_H       (MAP_H / MINIMAP_SCALE)    /* Hauteur minimap en pixels             */
#define MINIMAP_X       (SCREEN_W - MINIMAP_W - 10) /* Coin droit, avec marge de 10 px     */
#define MINIMAP_Y       10                          /* Coin haut, avec marge de 10 px       */

/* --- Nombre maximum d'objets dans le monde --- */
#define MAX_CAMPFIRES   6
#define MAX_TREES       28
#define MAX_HOUSES      4
#define MAX_ROCKS       12
#define MAX_WALLS       10

/* --- Animation du feu --- */
#define NUM_FIRE_FRAMES 4          /* 4 frames de sprite pour l'animation        */
#define FIRE_ANIM_DELAY 120        /* Durée de chaque frame en millisecondes      */

/* --- Effet de tremblement (screen shake) --- */
#define SHAKE_AMPLITUDE 6          /* Décalage maximum par axe en pixels          */
#define SHAKE_INTERVAL  40         /* Intervalle entre deux nouveaux offsets (ms)  */

/* --- Étoiles tombantes --- */
#define MAX_STARS       120        /* Nombre d'étoiles simultanément à l'écran    */
#define STAR_SPEED_MIN  1          /* Vitesse minimum de chute (pixels/frame)      */
#define STAR_SPEED_MAX  4          /* Vitesse maximum de chute (pixels/frame)      */


/* =========================================================
 *  FONCTIONS UTILITAIRES INTERNES (static = privées à ce fichier)
 *  Ces trois fonctions simplifient les opérations SDL répétitives.
 * ========================================================= */

/**
 * makeTexture — Crée une texture SDL vide en mode "render target".
 *
 * SDL_TEXTUREACCESS_TARGET permet de dessiner dans cette texture
 * via SDL_SetRenderTarget, comme on dessinerait hors-écran.
 * SDL_BLENDMODE_BLEND permet la transparence (canal alpha).
 *
 * @param r  Renderer SDL courant
 * @param w  Largeur de la texture en pixels
 * @param h  Hauteur de la texture en pixels
 * @return   Pointeur vers la nouvelle texture
 */
static SDL_Texture *makeTexture(SDL_Renderer *r, int w, int h) {
    SDL_Texture *t = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA8888,
                                       SDL_TEXTUREACCESS_TARGET, w, h);
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    return t;
}

/**
 * setRender — Redirige le rendu SDL vers une texture cible (hors-écran).
 *
 * Tout dessin SDL après cet appel ira dans la texture t.
 * Appeler setRender(r, NULL) rétablit le rendu vers l'écran.
 */
static void setRender(SDL_Renderer *r, SDL_Texture *t) {
    SDL_SetRenderTarget(r, t);
}

/**
 * fillRect — Dessine un rectangle plein avec une couleur RGBA.
 *
 * Raccourci pour SDL_SetRenderDrawColor + SDL_RenderFillRect.
 */
static void fillRect(SDL_Renderer *r, int x, int y, int w, int h,
                     Uint8 R, Uint8 G, Uint8 B, Uint8 A) {
    SDL_SetRenderDrawColor(r, R, G, B, A);
    SDL_Rect rc = {x, y, w, h};
    SDL_RenderFillRect(r, &rc);
}

/**
 * drawLine — Dessine une ligne de couleur RGB (alpha toujours 255).
 */
static void drawLine(SDL_Renderer *r, int x1, int y1, int x2, int y2,
                     Uint8 R, Uint8 G, Uint8 B) {
    SDL_SetRenderDrawColor(r, R, G, B, 255);
    SDL_RenderDrawLine(r, x1, y1, x2, y2);
}


/* =========================================================
 *  TEXTURES PROCÉDURALES
 *  Toutes les images du jeu sont générées par code (pas de fichiers PNG).
 *  Chaque fonction crée une texture hors-écran, la dessine,
 *  puis remet le renderer sur l'écran (SDL_SetRenderTarget NULL).
 * ========================================================= */

/**
 * createForestBackground — Génère le fond de forêt (MAP_W × MAP_H px).
 *
 * Étapes :
 *  1. Remplissage vert très sombre (couleur de base de la nuit)
 *  2. 600 touffes d'herbe aléatoires (rectangles verts légèrement variés)
 *  3. Vignette de bordure : dégradé sombre sur les 4 côtés (effet tunnel)
 *
 * srand(42) garantit que la disposition de l'herbe est identique à chaque lancement.
 */
SDL_Texture *createForestBackground(SDL_Renderer *r) {
    SDL_Texture *t = makeTexture(r, MAP_W, MAP_H);
    setRender(r, t);

    /* Fond vert nuit uniforme */
    fillRect(r, 0, 0, MAP_W, MAP_H, 18, 28, 12, 255);

    /* Touffes d'herbe aléatoires mais reproductibles */
    srand(42);
    for (int i = 0; i < 600; i++) {
        int x = rand() % MAP_W;
        int y = rand() % MAP_H;
        int s = 20 + rand() % 60;          /* Taille entre 20 et 80 px    */
        Uint8 g = 30 + rand() % 30;        /* Vert légèrement variable     */
        fillRect(r, x, y, s, s/2, 10, g, 8, 255);
    }

    /* Vignette bords : 8 couches de plus en plus opaques */
    for (int i = 0; i < 8; i++) {
        Uint8 a = (Uint8)(20 + i * 5);
        fillRect(r, 0, 0, MAP_W, 30 + i*10, 5, 15, 5, a);          /* Haut  */
        fillRect(r, 0, MAP_H - 30 - i*10, MAP_W, 30 + i*10, 5, 15, 5, a); /* Bas */
    }

    SDL_SetRenderTarget(r, NULL);  /* Retour au renderer principal */
    return t;
}

/**
 * createPlayerTexture — Génère le sprite du personnage (PLAYER_W × PLAYER_H).
 *
 * Le joueur est dessiné avec des rectangles colorés :
 *   - Corps   : marron foncé (vêtements)
 *   - Tête    : couleur peau
 *   - Yeux    : blancs + pupilles noires
 *   - Bras    : de chaque côté du corps
 *   - Jambes  : en bas du corps
 */
SDL_Texture *createPlayerTexture(SDL_Renderer *r) {
    SDL_Texture *t = makeTexture(r, PLAYER_W, PLAYER_H);
    setRender(r, t);

    /* Fond transparent */
    SDL_SetRenderDrawColor(r, 0, 0, 0, 0);
    SDL_RenderClear(r);

    fillRect(r,  8, 20, 24, 32, 180, 100,  60, 255);  /* Corps (vêtement marron)  */
    fillRect(r, 10,  2, 20, 18, 220, 170, 130, 255);  /* Tête (peau)              */
    fillRect(r, 13,  7,  5,  4, 255, 255, 255, 255);  /* Œil gauche (blanc)       */
    fillRect(r, 22,  7,  5,  4, 255, 255, 255, 255);  /* Œil droit (blanc)        */
    fillRect(r, 15,  8,  2,  2,  10,  10,  10, 255);  /* Pupille gauche           */
    fillRect(r, 24,  8,  2,  2,  10,  10,  10, 255);  /* Pupille droite           */
    fillRect(r,  0, 22, 10,  8, 200, 140,  80, 255);  /* Bras gauche              */
    fillRect(r, 30, 22, 10,  8, 200, 140,  80, 255);  /* Bras droit               */
    fillRect(r,  9, 52,  9, 12,  60,  40,  20, 255);  /* Jambe gauche             */
    fillRect(r, 22, 52,  9, 12,  60,  40,  20, 255);  /* Jambe droite             */

    SDL_SetRenderTarget(r, NULL);
    return t;
}

/**
 * createTreeTexture — Génère un arbre stylisé (70 × 140 px).
 *
 * Structure : tronc marron + 3 couches de feuillage vert de plus en plus hautes
 * + deux lignes de branche pour donner du volume.
 */
SDL_Texture *createTreeTexture(SDL_Renderer *r) {
    SDL_Texture *t = makeTexture(r, 70, 140);
    setRender(r, t);

    SDL_SetRenderDrawColor(r, 0, 0, 0, 0);
    SDL_RenderClear(r);

    fillRect(r, 28, 90, 14, 50,  60, 35, 15, 255);  /* Tronc                  */
    fillRect(r, 10, 55, 50, 45,  10, 50,  8, 255);  /* Feuillage bas (large)  */
    fillRect(r, 15, 30, 40, 35,   5, 45,  5, 255);  /* Feuillage milieu       */
    fillRect(r, 20,  8, 30, 28,   8, 38,  6, 255);  /* Feuillage haut (pointe)*/
    drawLine(r, 35, 90,  5, 60,  30, 20, 10);        /* Branche gauche         */
    drawLine(r, 35, 90, 65, 65,  30, 20, 10);        /* Branche droite         */
    fillRect(r, 28,100, 14,  6,  20, 60, 20, 180);  /* Base du tronc (ombre)  */

    SDL_SetRenderTarget(r, NULL);
    return t;
}

/**
 * createHouseTexture — Génère une maison (130 × 140 px).
 *
 * Éléments :
 *   - Mur principal rectangulaire
 *   - Toit triangulaire (dessiné ligne par ligne)
 *   - Porte centrale
 *   - Deux fenêtres avec vitre jaune (lumière allumée)
 */
SDL_Texture *createHouseTexture(SDL_Renderer *r) {
    SDL_Texture *t = makeTexture(r, 130, 140);
    setRender(r, t);

    SDL_SetRenderDrawColor(r, 0, 0, 0, 0);
    SDL_RenderClear(r);

    fillRect(r, 5, 55, 120, 85, 80, 65, 50, 255);   /* Mur principal          */

    /* Contour du toit */
    SDL_SetRenderDrawColor(r, 50, 30, 20, 255);
    SDL_RenderDrawLine(r, 65, 5, 5, 55);             /* Versant gauche         */
    SDL_RenderDrawLine(r, 65, 5, 125, 55);           /* Versant droit          */
    SDL_RenderDrawLine(r, 5, 55, 125, 55);           /* Base du toit           */

    /* Remplissage du toit ligne par ligne (triangle) */
    for (int y = 5; y <= 55; y++) {
        int half = (int)((y - 5) * 60.0 / 50.0);    /* Largeur croît avec y   */
        fillRect(r, 65 - half, y, half * 2, 1, 40, 25, 15, 255);
    }

    fillRect(r, 52, 90, 26, 50, 35, 20, 10, 255);   /* Porte (bois sombre)    */
    fillRect(r, 54, 92, 10, 20, 15,  8,  4, 255);   /* Fenêtre de porte       */
    fillRect(r, 15, 70, 28, 22, 20, 18,  5, 255);   /* Cadre fenêtre gauche   */
    fillRect(r, 87, 70, 28, 22, 20, 18,  5, 255);   /* Cadre fenêtre droite   */
    fillRect(r, 17, 72, 24, 18, 80, 70, 20, 180);   /* Vitre gauche (jaune)   */
    fillRect(r, 89, 72, 24, 18, 80, 70, 20, 180);   /* Vitre droite (jaune)   */
    drawLine(r, 30, 55, 25, 80, 60, 45, 30);         /* Ombre gauche           */
    drawLine(r, 100, 60, 105, 90, 60, 45, 30);       /* Ombre droite           */

    SDL_SetRenderTarget(r, NULL);
    return t;
}

/**
 * createRockTexture — Génère un rocher (60 × 45 px).
 *
 * Superposition de rectangles décalés pour simuler une forme arrondie :
 * base large, puis couches plus étroites et claires vers le haut.
 * Petite touffe de mousse verte ajoutée pour le réalisme.
 */
SDL_Texture *createRockTexture(SDL_Renderer *r) {
    SDL_Texture *t = makeTexture(r, 60, 45);
    setRender(r, t);

    SDL_SetRenderDrawColor(r, 0, 0, 0, 0);
    SDL_RenderClear(r);

    fillRect(r,  5, 15, 50, 30, 100, 95, 90, 255);  /* Base grise (large)     */
    fillRect(r, 12,  8, 36, 20, 115,110,105, 255);  /* Couche intermédiaire   */
    fillRect(r, 20,  4, 20, 12, 130,125,120, 255);  /* Sommet (plus clair)    */
    fillRect(r,  5, 35, 50,  5,  70, 65, 60, 200);  /* Ombre portée           */
    fillRect(r,  8, 18,  8, 20,  85, 80, 75, 180);  /* Creux latéral gauche   */
    fillRect(r, 10, 10, 12,  5,  40, 80, 40, 150);  /* Mousse verte           */

    SDL_SetRenderTarget(r, NULL);
    return t;
}

/**
 * createCarTexture — Génère une voiture abandonnée (180 × 90 px).
 *
 * Vue latérale : carrosserie, cabine vitrée, roues, phares et feux arrière.
 * Les lignes blanches simulent le reflet sur le pare-brise.
 */
SDL_Texture *createCarTexture(SDL_Renderer *r) {
    SDL_Texture *t = makeTexture(r, 180, 90);
    setRender(r, t);

    SDL_SetRenderDrawColor(r, 0, 0, 0, 0);
    SDL_RenderClear(r);

    fillRect(r,   5, 35, 170, 45,  55, 50, 45, 255); /* Carrosserie principale */
    fillRect(r,  80, 10,  90, 30,  45, 40, 38, 255); /* Cabine (haut)          */
    fillRect(r,  83, 12,  84, 26,  40, 55, 60, 180); /* Vitres (bleu-vert)     */
    drawLine(r, 100, 12, 115, 35, 200, 200, 200);     /* Reflet vitre 1         */
    drawLine(r, 115, 35, 140, 20, 200, 200, 200);     /* Reflet vitre 2         */
    fillRect(r,  15, 68,  35, 22,  25, 25, 25, 255);  /* Roue avant             */
    fillRect(r, 130, 68,  35, 22,  25, 25, 25, 255);  /* Roue arrière           */
    fillRect(r,  22, 72,  21, 14,  60, 60, 60, 255);  /* Jante avant            */
    fillRect(r, 137, 72,  21, 14,  60, 60, 60, 255);  /* Jante arrière          */
    fillRect(r,   5, 55,  30, 10, 120, 50, 10, 200);  /* Feu avant (orange)     */
    fillRect(r, 145, 50,  25, 15, 120, 50, 10, 200);  /* Feu arrière (orange)   */
    fillRect(r,   8, 40,  18, 12,  40, 38, 35, 255);  /* Détail avant           */
    fillRect(r, 154, 40,  18, 12,  40, 38, 35, 255);  /* Détail arrière         */

    SDL_SetRenderTarget(r, NULL);
    return t;
}

/**
 * createWallTexture — Génère un mur en briques (80 × MAP_H px).
 *
 * Le mur est aussi haut que la map entière (tile vertical répété).
 * Lignes horizontales tous les 30 px = rangées de briques.
 * Lignes verticales décalées une rangée sur deux (motif en quinconce).
 */
SDL_Texture *createWallTexture(SDL_Renderer *r) {
    SDL_Texture *t = makeTexture(r, 80, MAP_H);
    setRender(r, t);

    SDL_SetRenderDrawColor(r, 0, 0, 0, 0);
    SDL_RenderClear(r);

    fillRect(r, 0, 0, 80, MAP_H, 70, 60, 50, 255);  /* Fond couleur brique    */

    /* Lignes de mortier horizontales (séparent les rangées) */
    for (int y = 0; y < MAP_H; y += 30)
        drawLine(r, 0, y, 80, y, 50, 40, 30);

    /* Lignes de mortier verticales en quinconce */
    for (int y = 0; y < MAP_H; y += 60)
        for (int x = 0; x < 80; x += 40) {
            int offset = (y / 30 % 2) ? 20 : 0;   /* Décalage alterné        */
            drawLine(r, x + offset, y, x + offset, y + 30, 50, 40, 30);
        }

    SDL_SetRenderTarget(r, NULL);
    return t;
}

/**
 * createFireFrame — Génère une frame de l'animation du feu (40 × 50 px).
 *
 * @param frame  Indice 0-3 : chaque frame a une forme de flamme légèrement différente
 *
 * Structure :
 *   - Base rouge foncé (braises)
 *   - Corps principal de la flamme (orange)
 *   - Pointe de flamme (jaune clair)
 *   - Lueur diffuse en dessous (cercles semi-transparents orange)
 */
SDL_Texture *createFireFrame(SDL_Renderer *r, int frame) {
    SDL_Texture *t = makeTexture(r, 40, 50);
    setRender(r, t);

    SDL_SetRenderDrawColor(r, 0, 0, 0, 0);
    SDL_RenderClear(r);

    fillRect(r, 8, 38, 24, 8, 180, 60, 5, 255);  /* Braises (base rouge-orange) */

    /* Corps de la flamme : forme légèrement différente selon la frame */
    if (frame == 0) {
        fillRect(r, 12, 20, 16, 22, 220, 100,  5, 240);  /* Corps              */
        fillRect(r, 16,  8, 10, 18, 255, 180, 20, 220);  /* Flamme médiane     */
        fillRect(r, 18,  2,  6, 12, 255, 230,100, 200);  /* Pointe             */
    } else if (frame == 1) {
        fillRect(r, 10, 18, 18, 24, 220,  90,  5, 240);
        fillRect(r, 14,  6, 12, 18, 255, 160, 15, 220);
        fillRect(r, 17,  1,  7, 10, 255, 220, 80, 200);
        fillRect(r, 22, 10,  8, 14, 255, 140, 10, 180);  /* Langue latérale    */
    } else if (frame == 2) {
        fillRect(r, 11, 16, 20, 26, 230,  80,  5, 240);
        fillRect(r, 15,  5, 11, 16, 255, 150, 10, 220);
        fillRect(r, 14,  0,  9, 10, 255, 210, 60, 200);
    } else {
        fillRect(r,  9, 20, 20, 22, 215,  95,  5, 240);
        fillRect(r, 13,  9, 13, 16, 255, 170, 18, 220);
        fillRect(r, 19,  3,  7, 11, 255, 225, 90, 200);
    }

    /* Lueur orange diffuse : 6 halos concentriques de plus en plus transparents */
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    for (int i = 0; i < 6; i++) {
        Uint8 a = (Uint8)(40 - i * 6);
        fillRect(r, 20 - 10 - i*3, 25 - i*2, 20 + i*6, 20 + i*2, 255, 120, 0, a);
    }

    SDL_SetRenderTarget(r, NULL);
    return t;
}

/**
 * createMinimapBg — Fond vert très sombre de la minimap (MINIMAP_W × MINIMAP_H).
 */
SDL_Texture *createMinimapBg(SDL_Renderer *r) {
    SDL_Texture *t = makeTexture(r, MINIMAP_W, MINIMAP_H);
    setRender(r, t);
    fillRect(r, 0, 0, MINIMAP_W, MINIMAP_H, 8, 25, 6, 220);
    SDL_SetRenderTarget(r, NULL);
    return t;
}

/**
 * createPlayerDot — Petit carré rouge 6×6 px pour marquer le joueur sur la minimap.
 * (Remplacé dans renderMinimap par le vrai sprite, mais gardé pour compatibilité.)
 */
SDL_Texture *createPlayerDot(SDL_Renderer *r) {
    SDL_Texture *t = makeTexture(r, 6, 6);
    setRender(r, t);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 0);
    SDL_RenderClear(r);
    fillRect(r, 0, 0, 6, 6, 255, 50, 50, 255);  /* Rouge vif            */
    SDL_SetRenderTarget(r, NULL);
    return t;
}


/* =========================================================
 *  INITIALISATION SDL
 * ========================================================= */

/**
 * initSDL — Initialise tout le système SDL et prépare l'état de jeu.
 *
 * Étapes :
 *  1. memset à zéro (toutes les valeurs null/0)
 *  2. SDL_Init : vidéo + audio
 *  3. Mix_OpenAudio : sous-système audio à 44100 Hz stéréo
 *  4. Création fenêtre et renderer accéléré
 *  5. Mode de blending global (transparence)
 *  6. srand(time) pour que les arbres soient différents à chaque lancement
 *  7. Création de toutes les textures procédurales
 *  8. Initialisation du joueur au centre de la map
 *  9. Configuration caméra et flag running
 * 10. initStars : distribue les étoiles aléatoirement
 *
 * @return 1 si tout a réussi, 0 en cas d'erreur fatale
 */
int initSDL(GameState *gs) {
    memset(gs, 0, sizeof(GameState));   /* Remet tout à zéro (pointeurs NULL, int 0) */

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) < 0) {
        fprintf(stderr, "SDL_Init error: %s\n", SDL_GetError());
        return 0;
    }
    if (Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 2048) < 0)
        fprintf(stderr, "Mix_OpenAudio error: %s\n", Mix_GetError());

    gs->window = SDL_CreateWindow("Silent Forest - Horror",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        SCREEN_W, SCREEN_H, SDL_WINDOW_SHOWN);
    if (!gs->window) return 0;

    /* SDL_RENDERER_TARGETTEXTURE requis pour dessiner dans des textures */
    gs->renderer = SDL_CreateRenderer(gs->window, -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_TARGETTEXTURE);
    if (!gs->renderer) return 0;

    SDL_SetRenderDrawBlendMode(gs->renderer, SDL_BLENDMODE_BLEND);
    srand((unsigned int)time(NULL));   /* Graine aléatoire pour la disposition des arbres */

    /* Génération de toutes les textures procédurales */
    gs->bgTexture    = createForestBackground(gs->renderer);
    gs->playerTex    = createPlayerTexture(gs->renderer);
    gs->treeTex      = createTreeTexture(gs->renderer);
    gs->houseTex     = createHouseTexture(gs->renderer);
    gs->rockTex      = createRockTexture(gs->renderer);
    gs->carTex       = createCarTexture(gs->renderer);
    gs->wallTex      = createWallTexture(gs->renderer);
    gs->minimapBgTex = createMinimapBg(gs->renderer);
    gs->playerDotTex = createPlayerDot(gs->renderer);
    for (int i = 0; i < NUM_FIRE_FRAMES; i++)
        gs->fireTex[i] = createFireFrame(gs->renderer, i);

    /* Joueur positionné au centre de la map */
    gs->player.w           = PLAYER_W;
    gs->player.h           = PLAYER_H;
    gs->player.x           = MAP_W / 2.0f;
    gs->player.y           = MAP_H / 2.0f;
    gs->player.facingRight = 1;
    gs->player.inFire      = 0;

    /* Caméra de la taille de l'écran */
    gs->camera.w = SCREEN_W;
    gs->camera.h = SCREEN_H;
    gs->running  = 1;

    initStars(gs);
    return 1;
}


/* =========================================================
 *  CHARGEMENT DES SONS
 * ========================================================= */

/**
 * loadSounds — Charge les trois fichiers WAV et lance la musique de fond.
 *
 * Canaux SDL_mixer utilisés :
 *   -1 = canal automatique (Mix_PlayChannel alloue le premier libre)
 *    1 = canal dédié aux sons de pas (pour pouvoir les contrôler)
 *    2 = canal dédié au cri (pour le stopper avec Mix_HaltChannel)
 *
 * Les fichiers doivent être dans le répertoire courant de l'exécutable.
 * Si un fichier est absent, son pointeur reste NULL et son utilisation
 * est ignorée dans le code (vérification if(gs->xxx)).
 */
int loadSounds(GameState *gs) {
    gs->bgMusic     = Mix_LoadMUS("universfield-horror-background-atmosphere-156462.wav");
    gs->screamSound = Mix_LoadWAV("freesound_community-man-screaming-6373.wav");
    gs->stepSound   = Mix_LoadWAV("kokoreli777-walking-on-a-gravel-169409.wav");

    /* Musique de fond en boucle (-1 = infini), volume modéré */
    if (gs->bgMusic)     { Mix_PlayMusic(gs->bgMusic, -1); Mix_VolumeMusic(60); }
    /* Cri : volume maximum (128) */
    if (gs->screamSound) Mix_VolumeChunk(gs->screamSound, 128);
    /* Pas : volume plus discret (70/128) */
    if (gs->stepSound)   Mix_VolumeChunk(gs->stepSound, 70);
    return 1;
}


/* =========================================================
 *  POPULATION DU MONDE
 * ========================================================= */

/**
 * isClear — Vérifie qu'un rectangle ne chevauche aucun objet déjà placé.
 *
 * Utilisé par populateWorld pour éviter que les arbres apparaissent
 * sur d'autres objets ou dans la zone de spawn du joueur.
 *
 * @param rect    Rectangle à tester
 * @param placed  Tableau des rectangles déjà placés
 * @param count   Nombre d'éléments dans placed
 * @param margin  Marge supplémentaire autour de chaque objet (espacement)
 * @return 1 si la zone est libre, 0 si chevauchement détecté
 */
static int isClear(SDL_Rect rect, SDL_Rect *placed, int count, int margin) {
    /* Agrandit le rectangle à tester par la marge */
    SDL_Rect inf = {rect.x - margin, rect.y - margin,
                    rect.w + margin*2, rect.h + margin*2};
    for (int i = 0; i < count; i++) {
        SDL_Rect p2 = {placed[i].x - margin, placed[i].y - margin,
                       placed[i].w + margin*2, placed[i].h + margin*2};
        /* Test AABB (Axis-Aligned Bounding Box) */
        if (inf.x < p2.x + p2.w && inf.x + inf.w > p2.x &&
            inf.y < p2.y + p2.h && inf.y + inf.h > p2.y)
            return 0;  /* Chevauchement détecté */
    }
    return 1;  /* Pas de chevauchement : zone libre */
}

/**
 * populateWorld — Place tous les objets du monde dans le GameState.
 *
 * Ordre de placement (important pour éviter les chevauchements) :
 *  1. Zone de spawn du joueur (réservée en premier)
 *  2. Murs de bordure supérieure (segments de 80 px)
 *  3. Feux de camping (positions fixes prédéfinies)
 *  4. Maisons (positions fixes)
 *  5. Voiture abandonnée (unique)
 *  6. Rochers (positions fixes)
 *  7. Arbres (placement aléatoire avec détection de chevauchement)
 */
void populateWorld(GameState *gs) {
    SDL_Rect placed[200];   /* Historique des positions déjà occupées     */
    int nPlaced = 0;
    int margin  = 80;       /* Distance minimale entre objets             */

    /* Réserver la zone de spawn du joueur pour qu'aucun objet n'y soit placé */
    SDL_Rect spawnZone = {(int)gs->player.x - 150, (int)gs->player.y - 150, 300, 300};
    placed[nPlaced++] = spawnZone;

    /* --- Murs de bordure (rangée du haut, segments de 80×80) --- */
    int wi = 0;
    for (int x = 0; x < MAP_W && wi < MAX_WALLS; x += 80) {
        gs->walls[wi].rect   = (SDL_Rect){x, 0, 80, 80};
        gs->walls[wi].active = 1;
        placed[nPlaced++]    = gs->walls[wi].rect;
        wi++;
    }

    /* --- Feux de camping (coordonnées prédéfinies) --- */
    int cfCoords[MAX_CAMPFIRES][2] = {
        {600,600},{1200,800},{2000,500},{700,1800},{2500,1200},{1600,1500}
    };
    for (int i = 0; i < MAX_CAMPFIRES; i++) {
        gs->campfires[i].rect          = (SDL_Rect){cfCoords[i][0], cfCoords[i][1], 40, 50};
        gs->campfires[i].active        = 1;
        gs->campfires[i].frame         = i % NUM_FIRE_FRAMES;  /* Frames décalées = pas en sync */
        gs->campfires[i].lastFrameTime = SDL_GetTicks();
        placed[nPlaced++]              = gs->campfires[i].rect;
    }

    /* --- Maisons --- */
    int hCoords[MAX_HOUSES][2] = {
        {300,300},{2600,400},{500,1900},{2400,1800}
    };
    for (int i = 0; i < MAX_HOUSES; i++) {
        gs->houses[i].rect   = (SDL_Rect){hCoords[i][0], hCoords[i][1], 130, 140};
        gs->houses[i].active = 1;
        placed[nPlaced++]    = gs->houses[i].rect;
    }

    /* --- Voiture abandonnée (unique, position fixe) --- */
    gs->car.rect   = (SDL_Rect){1500, 400, 180, 90};
    gs->car.active = 1;
    placed[nPlaced++] = gs->car.rect;

    /* --- Rochers (positions fixes) --- */
    int rCoords[MAX_ROCKS][2] = {
        {400,700},{900,300},{1800,700},{2700,900},{300,1400},{1100,1600},
        {2100,1800},{2800,400},{1400,900},{600,2000},{1900,300},{2300,1400}
    };
    for (int i = 0; i < MAX_ROCKS; i++) {
        gs->rocks[i].rect   = (SDL_Rect){rCoords[i][0], rCoords[i][1], 60, 45};
        gs->rocks[i].active = 1;
        placed[nPlaced++]   = gs->rocks[i].rect;
    }

    /* --- Arbres (positions aléatoires, avec évitement des autres objets) --- */
    for (int i = 0; i < MAX_TREES; i++) {
        SDL_Rect tr;
        int tries = 0;
        do {
            /* Position aléatoire à 100 px des bords */
            tr.x = 100 + rand() % (MAP_W - 200);
            tr.y = 100 + rand() % (MAP_H - 200);
            tr.w = 70; tr.h = 140;
            tries++;
        } while (!isClear(tr, placed, nPlaced, margin) && tries < 100);
        /* Si après 100 essais aucune position libre, l'arbre est quand même placé */
        gs->trees[i].rect   = tr;
        gs->trees[i].active = 1;
        placed[nPlaced++]   = tr;
    }
}

/**
 * initMinimap — Initialise la structure Minimap du GameState.
 *
 * Crée la texture renderTex (off-screen) dans laquelle toute la minimap
 * sera dessinée chaque frame, avant d'être copiée d'un coup à l'écran.
 * Cette technique évite le flickering et permet de dessiner avec un
 * render target propre.
 */
void initMinimap(GameState *gs) {
    gs->minimap.bgTexture   = gs->minimapBgTex;
    gs->minimap.minimapPos  = (SDL_Rect){MINIMAP_X, MINIMAP_Y, MINIMAP_W, MINIMAP_H};
    gs->minimap.playerDot   = gs->playerDotTex;
    gs->minimap.playerPos   = (SDL_Rect){MINIMAP_X, MINIMAP_Y, 6, 6};

    /* Texture de rendu off-screen : tout le contenu minimap y est dessiné */
    gs->minimap.renderTex   = SDL_CreateTexture(gs->renderer,
                                  SDL_PIXELFORMAT_RGBA8888,
                                  SDL_TEXTUREACCESS_TARGET,
                                  MINIMAP_W, MINIMAP_H);
    SDL_SetTextureBlendMode(gs->minimap.renderTex, SDL_BLENDMODE_BLEND);
}


/* =========================================================
 *  GESTION DES ENTRÉES
 * ========================================================= */

/**
 * handleInput — Traite les événements SDL (appelé pour chaque événement de la file).
 *
 * Seuls deux événements sont gérés ici :
 *   - SDL_QUIT    : fermeture de la fenêtre (croix de la fenêtre)
 *   - SDLK_ESCAPE : touche Échap (quitter proprement)
 *
 * Le déplacement continu (maintien de touche) est géré dans updatePlayer
 * via SDL_GetKeyboardState, qui lit l'état instantané du clavier.
 */
void handleInput(GameState *gs, SDL_Event *e) {
    if (e->type == SDL_QUIT) gs->running = 0;
    if (e->type == SDL_KEYDOWN && e->key.keysym.sym == SDLK_ESCAPE) gs->running = 0;
}


/* =========================================================
 *  SYSTÈME DE COLLISIONS
 * ========================================================= */

/**
 * rectOverlap — Test AABB : retourne 1 si les deux rectangles se chevauchent.
 *
 * La condition est vraie si ET SEULEMENT SI aucune des 4 séparations possibles
 * n'existe. C'est le théorème des axes séparateurs (SAT) simplifié à l'AABB.
 */
int rectOverlap(SDL_Rect a, SDL_Rect b) {
    return (a.x < b.x + b.w && a.x + a.w > b.x &&
            a.y < b.y + b.h && a.y + a.h > b.y);
}

/**
 * resolveCollision — Résout la pénétration du joueur dans un obstacle.
 *
 * Algorithme en 3 étapes :
 *  1. Si pas de chevauchement réel → rien à faire
 *  2. Teste la position "X seul modifié" (y = ancienne valeur) :
 *       si pas de chevauchement → le mouvement X a causé la collision → annule X
 *  3. Sinon teste la position "Y seul modifié" :
 *       si pas de chevauchement → annule Y + remet velY à 0 (arrêt de chute)
 *  4. Sinon annule les deux axes (coin de l'obstacle)
 *
 * @param p      Joueur (modifié en place)
 * @param obs    Rectangle de l'obstacle
 * @param prevX  Position X avant ce frame
 * @param prevY  Position Y avant ce frame
 */
void resolveCollision(Player *p, SDL_Rect obs, float prevX, float prevY) {
    SDL_Rect pr = {(int)p->x, (int)p->y, p->w, p->h};
    if (!rectOverlap(pr, obs)) return;  /* Pas de collision → rien à faire */

    /* Teste si X seul causait la collision */
    SDL_Rect trX = {(int)prevX, (int)p->y,  p->w, p->h};
    /* Teste si Y seul causait la collision */
    SDL_Rect trY = {(int)p->x,  (int)prevY, p->w, p->h};

    if (!rectOverlap(trX, obs)) {
        p->x = prevX;                /* Collision venant du côté → annule X */
    } else if (!rectOverlap(trY, obs)) {
        p->y    = prevY;             /* Collision venant du haut/bas → annule Y */
        p->velY = 0;
    } else {
        p->x    = prevX;             /* Coin → annule les deux */
        p->y    = prevY;
        p->velY = 0;
    }
}

/**
 * checkAllCollisions — Applique resolveCollision avec tous les obstacles actifs.
 *
 * Limites de map vérifiées en premier (clamp simple sur les coordonnées).
 * Puis tous les tableaux d'objets statiques sont parcourus.
 */
void checkAllCollisions(GameState *gs) {
    Player *p    = &gs->player;
    float prevX  = p->prevX;
    float prevY  = p->prevY;

    /* Contraindre le joueur dans les limites de la map */
    if (p->x < 0)              p->x = 0;
    if (p->y < 0)              p->y = 0;
    if (p->x + p->w > MAP_W)   p->x = (float)(MAP_W - p->w);
    if (p->y + p->h > MAP_H)   p->y = (float)(MAP_H - p->h);

    for (int i = 0; i < MAX_TREES;  i++)
        if (gs->trees[i].active)  resolveCollision(p, gs->trees[i].rect,  prevX, prevY);
    for (int i = 0; i < MAX_HOUSES; i++)
        if (gs->houses[i].active) resolveCollision(p, gs->houses[i].rect, prevX, prevY);
    for (int i = 0; i < MAX_ROCKS;  i++)
        if (gs->rocks[i].active)  resolveCollision(p, gs->rocks[i].rect,  prevX, prevY);
    for (int i = 0; i < MAX_WALLS;  i++)
        if (gs->walls[i].active)  resolveCollision(p, gs->walls[i].rect,  prevX, prevY);
    if (gs->car.active)           resolveCollision(p, gs->car.rect,        prevX, prevY);
}


/* =========================================================
 *  MISE À JOUR DU JOUEUR
 *  Déplacement libre dans les 4 directions + saut avec gravité.
 *  Touches : flèches ou WASD pour se déplacer, ESPACE pour sauter.
 * ========================================================= */

/**
 * updatePlayer — Met à jour la position et l'état du joueur chaque frame.
 *
 * Flux :
 *  1. Sauvegarde prevX/prevY (nécessaire pour la résolution de collision)
 *  2. Lecture du clavier via SDL_GetKeyboardState (état continu)
 *  3. Déplacement horizontal (gauche/droite)
 *  4. Déplacement vertical libre (haut/bas) sans gravité
 *  5. Saut (ESPACE) : impulsion si onGround == 1
 *  6. Gravité appliquée si !onGround (simulation d'arc parabolique)
 *  7. Sol virtuel = bas de la map
 *  8. Résolution des collisions avec les obstacles
 *  9. Son de pas : joué toutes les 380 ms si isWalking
 */
void updatePlayer(GameState *gs) {
    Player        *p    = &gs->player;
    const Uint8   *keys = SDL_GetKeyboardState(NULL);  /* État du clavier ce frame */

    /* Sauvegarde de la position pour la résolution des collisions */
    p->prevX = p->x;
    p->prevY = p->y;

    p->isWalking = 0;  /* Réinitialisé chaque frame, posé à 1 si une touche de mouvement est appuyée */

    /* --- Déplacement horizontal --- */
    if (keys[SDL_SCANCODE_LEFT]  || keys[SDL_SCANCODE_A]) {
        p->x -= MOVE_SPEED;
        p->facingRight = 0;   /* Le joueur regarde à gauche → texture miroir */
        p->isWalking   = 1;
    }
    if (keys[SDL_SCANCODE_RIGHT] || keys[SDL_SCANCODE_D]) {
        p->x += MOVE_SPEED;
        p->facingRight = 1;
        p->isWalking   = 1;
    }

    /* --- Déplacement vertical libre (sans gravité, hors saut) --- */
    if (keys[SDL_SCANCODE_UP]   || keys[SDL_SCANCODE_W]) {
        p->y -= MOVE_SPEED;
        p->isWalking = 1;
    }
    if (keys[SDL_SCANCODE_DOWN] || keys[SDL_SCANCODE_S]) {
        p->y += MOVE_SPEED;
        p->isWalking = 1;
    }

    /* --- Saut : impulsion verticale si le joueur est au sol --- */
    if (keys[SDL_SCANCODE_SPACE] && p->onGround) {
        p->velY    = JUMP_FORCE;   /* Valeur négative = vers le haut        */
        p->onGround = 0;
    }

    /* --- Gravité : s'applique uniquement en l'air --- */
    if (!p->onGround) {
        p->velY += GRAVITY;    /* Accélération vers le bas chaque frame  */
        p->y    += p->velY;    /* Application de la vitesse verticale    */

        /* Sol virtuel : bas de la map */
        if (p->y + p->h >= MAP_H) {
            p->y       = (float)(MAP_H - p->h);
            p->velY    = 0;
            p->onGround = 1;
        }
    } else {
        p->velY = 0;  /* Au sol : pas de vitesse verticale résiduelle */
    }

    /* Résoudre les collisions avec tous les obstacles du monde */
    checkAllCollisions(gs);

    /* --- Son de pas : joué toutes les 380 ms pendant le déplacement --- */
    if (p->isWalking && gs->stepSound) {
        Uint32 now = SDL_GetTicks();
        if (now - p->stepTimer > 380) {
            Mix_PlayChannel(1, gs->stepSound, 0);  /* Canal 1, une fois */
            p->stepTimer = now;
        }
    }
}

/**
 * updateCamera — Centre la caméra sur le joueur en la contraignant aux bords de la map.
 *
 * La caméra est un rectangle de SCREEN_W×SCREEN_H dans le monde.
 * Son origine (x,y) est calculée pour centrer le joueur, puis clampée
 * pour ne jamais montrer l'extérieur de la map.
 */
void updateCamera(GameState *gs) {
    /* Centre sur le milieu du joueur */
    gs->camera.x = (int)gs->player.x + gs->player.w / 2 - SCREEN_W / 2;
    gs->camera.y = (int)gs->player.y + gs->player.h / 2 - SCREEN_H / 2;

    /* Contraindre la caméra dans les limites de la map */
    if (gs->camera.x < 0)                    gs->camera.x = 0;
    if (gs->camera.y < 0)                    gs->camera.y = 0;
    if (gs->camera.x + SCREEN_W > MAP_W)     gs->camera.x = MAP_W - SCREEN_W;
    if (gs->camera.y + SCREEN_H > MAP_H)     gs->camera.y = MAP_H - SCREEN_H;
}

/**
 * updateCampfires — Avance les frames d'animation de chaque feu actif.
 *
 * Chaque feu maintient son propre timestamp lastFrameTime.
 * Quand l'intervalle FIRE_ANIM_DELAY (120 ms) est écoulé,
 * la frame suivante est sélectionnée (modulo NUM_FIRE_FRAMES).
 */
void updateCampfires(GameState *gs) {
    Uint32 now = SDL_GetTicks();
    for (int i = 0; i < MAX_CAMPFIRES; i++) {
        if (!gs->campfires[i].active) continue;
        if (now - gs->campfires[i].lastFrameTime > FIRE_ANIM_DELAY) {
            gs->campfires[i].frame         = (gs->campfires[i].frame + 1) % NUM_FIRE_FRAMES;
            gs->campfires[i].lastFrameTime = now;
        }
    }
}


/* =========================================================
 *  COLLISION FEU ET DÉCLENCHEMENT DU CRI
 *
 *  Machine à états simple (deux états : inFire=0 / inFire=1) :
 *  - Transition 0→1 : le joueur entre dans un feu → démarre le cri en boucle
 *  - État 1          : le cri continue (rien à faire)
 *  - Transition 1→0 : le joueur sort du feu → arrête le cri
 *  - État 0          : silence (rien à faire)
 * ========================================================= */

/**
 * checkFireCollision — Détecte si le joueur touche un feu et gère l'audio.
 */
void checkFireCollision(GameState *gs) {
    Player   *p  = &gs->player;
    SDL_Rect  pr = {(int)p->x, (int)p->y, p->w, p->h};

    int nowInFire = 0;   /* 1 si le joueur touche au moins un feu ce frame */

    for (int i = 0; i < MAX_CAMPFIRES; i++) {
        if (!gs->campfires[i].active) continue;
        SDL_Rect fr     = gs->campfires[i].rect;
        SDL_Rect danger = {fr.x, fr.y, fr.w, fr.h};  /* Zone de danger exacte (sans marge) */
        if (rectOverlap(pr, danger)) {
            nowInFire = 1;
            break;  /* Un seul feu suffit → inutile de continuer la boucle */
        }
    }

    if (nowInFire && !p->inFire) {
        /* Entrée dans le feu : démarre le cri en boucle infinie */
        p->inFire      = 1;
        p->isScreaming = 1;
        if (gs->screamSound)
            Mix_PlayChannel(2, gs->screamSound, -1);  /* -1 = boucle infinie */
    } else if (!nowInFire && p->inFire) {
        /* Sortie du feu : arrête le cri */
        p->inFire      = 0;
        p->isScreaming = 0;
        Mix_HaltChannel(2);   /* Stoppe immédiatement le canal 2 */
    }
    /* Cas nowInFire && p->inFire : le son continue, rien à faire  */
    /* Cas !nowInFire && !p->inFire : pas de feu, rien à faire     */
}

/**
 * updateMinimap — Recalcule la position du point joueur sur la minimap.
 *
 * Facteurs d'échelle sx/sy convertissent les coordonnées monde en coordonnées minimap.
 * La position finale est en coordonnées écran (MINIMAP_X est l'offset de la minimap).
 */
void updateMinimap(GameState *gs) {
    float sx = (float)MINIMAP_W / MAP_W;   /* Facteur d'échelle horizontal */
    float sy = (float)MINIMAP_H / MAP_H;   /* Facteur d'échelle vertical   */
    gs->minimap.playerPos.x = MINIMAP_X + (int)(gs->player.x * sx);
    gs->minimap.playerPos.y = MINIMAP_Y + (int)(gs->player.y * sy);
    gs->minimap.playerPos.w = 6;
    gs->minimap.playerPos.h = 6;
}


/* =========================================================
 *  EFFET DE TREMBLEMENT (SCREEN SHAKE)
 *  Actif uniquement quand le joueur est dans un feu.
 *  Génère de nouveaux offsets aléatoires toutes les SHAKE_INTERVAL ms.
 * ========================================================= */

/**
 * updateShake — Met à jour les offsets de tremblement.
 *
 * Si le joueur n'est pas dans le feu : remise à zéro (pas de tremblement).
 * Sinon : toutes les SHAKE_INTERVAL ms, tire de nouveaux offsets aléatoires
 * dans [-SHAKE_AMPLITUDE, +SHAKE_AMPLITUDE] pour X et Y.
 * Ces offsets sont ajoutés à toutes les positions de rendu dans renderFrame.
 */
void updateShake(GameState *gs) {
    if (!gs->player.inFire) {
        gs->shakeOffsetX = 0;
        gs->shakeOffsetY = 0;
        return;
    }
    Uint32 now = SDL_GetTicks();
    if (now - gs->shakeTimer >= SHAKE_INTERVAL) {
        /* Formule : (rand % plage) - moitié_de_plage → centré sur 0 */
        gs->shakeOffsetX = (rand() % (SHAKE_AMPLITUDE * 2 + 1)) - SHAKE_AMPLITUDE;
        gs->shakeOffsetY = (rand() % (SHAKE_AMPLITUDE * 2 + 1)) - SHAKE_AMPLITUDE;
        gs->shakeTimer   = now;
    }
}


/* =========================================================
 *  ÉTOILES TOMBANTES
 *  120 étoiles (MAX_STARS) tombent en permanence dans le monde.
 *  Elles sont recyclées quand elles dépassent le bas de la map.
 * ========================================================= */

/**
 * initStars — Distribue les étoiles aléatoirement dans tout le monde.
 *
 * Position initiale aléatoire (pas regroupées en haut) pour un
 * démarrage visuellement immédiat avec des étoiles partout.
 */
void initStars(GameState *gs) {
    for (int i = 0; i < MAX_STARS; i++) {
        gs->stars[i].x     = (float)(rand() % MAP_W);
        gs->stars[i].y     = (float)(rand() % MAP_H);
        gs->stars[i].speed = STAR_SPEED_MIN + (rand() % (STAR_SPEED_MAX - STAR_SPEED_MIN + 1));
        gs->stars[i].size  = 1 + rand() % 2;  /* Taille 1 ou 2 px (agrandie à l'affichage) */
    }
}

/**
 * updateStars — Fait tomber toutes les étoiles et les recycle.
 *
 * Chaque étoile descend de `speed` pixels par frame.
 * Quand y > MAP_H (sort par le bas), elle réapparaît :
 *   - y = 0 (haut de la map)
 *   - x aléatoire
 *   - nouvelle vitesse et nouvelle taille
 */
void updateStars(GameState *gs) {
    for (int i = 0; i < MAX_STARS; i++) {
        gs->stars[i].y += gs->stars[i].speed;
        if (gs->stars[i].y > MAP_H) {
            gs->stars[i].y     = 0;
            gs->stars[i].x     = (float)(rand() % MAP_W);
            gs->stars[i].speed = STAR_SPEED_MIN + (rand() % (STAR_SPEED_MAX - STAR_SPEED_MIN + 1));
            gs->stars[i].size  = 1 + rand() % 2;
        }
    }
}


/* =========================================================
 *  FONCTIONS UTILITAIRES DE RENDU (static = privées)
 * ========================================================= */

/**
 * worldToScreen — Convertit un rectangle du monde en coordonnées écran.
 *
 * Soustrait l'offset caméra et ajoute le shake pour que tous les éléments
 * tremblent de la même manière lors de l'effet de screen shake.
 *
 * @param world  Rectangle en coordonnées monde
 * @param cam    Rectangle caméra courant
 * @param shakeX Décalage horizontal du tremblement
 * @param shakeY Décalage vertical du tremblement
 * @return       Rectangle en coordonnées écran
 */
static SDL_Rect worldToScreen(SDL_Rect world, SDL_Rect cam, int shakeX, int shakeY) {
    return (SDL_Rect){world.x - cam.x + shakeX,
                      world.y - cam.y + shakeY,
                      world.w, world.h};
}

/**
 * isVisible — Retourne 1 si le rectangle est (au moins partiellement) visible par la caméra.
 *
 * Optimisation : évite de soumettre des milliers d'objets hors-écran au renderer.
 */
static int isVisible(SDL_Rect world, SDL_Rect cam) {
    return (world.x + world.w > cam.x && world.x < cam.x + cam.w &&
            world.y + world.h > cam.y && world.y < cam.y + cam.h);
}


/* =========================================================
 *  FONCTIONS DE RENDU (une par type d'élément du monde)
 *  Toutes reçoivent gs en paramètre et utilisent gs->renderer.
 * ========================================================= */

/**
 * renderBackground — Dessine la portion visible du fond de forêt.
 *
 * SDL_RenderCopy avec src = camera : copie exactement ce que la caméra voit.
 * Le shake est appliqué sur la destination (décale légèrement l'image).
 */
void renderBackground(GameState *gs) {
    SDL_Rect src = gs->camera;                          /* Source = ce que voit la caméra  */
    int sx = gs->shakeOffsetX;
    int sy = gs->shakeOffsetY;
    SDL_Rect dst = {sx, sy, SCREEN_W, SCREEN_H};        /* Destination avec shake          */
    SDL_RenderCopy(gs->renderer, gs->bgTexture, &src, &dst);
}

/**
 * renderStars — Dessine les étoiles tombantes sur l'écran principal.
 *
 * Couleur : blanches en temps normal, ROUGES quand le joueur est dans un feu
 * (intensifie l'atmosphère d'horreur).
 * Filtre d'affichage : seules les étoiles dans le champ de la caméra sont dessinées.
 * Taille affichée = size + 2 (donc 3 ou 4 px à l'écran).
 */
void renderStars(GameState *gs) {
    int inFire = gs->player.inFire;
    int sx = gs->shakeOffsetX;
    int sy = gs->shakeOffsetY;
    SDL_SetRenderDrawBlendMode(gs->renderer, SDL_BLENDMODE_BLEND);
    for (int i = 0; i < MAX_STARS; i++) {
        int screenX = (int)gs->stars[i].x - gs->camera.x + sx;
        int screenY = (int)gs->stars[i].y - gs->camera.y + sy;
        /* Culling : ne dessine que si visible (avec marge de 2 px) */
        if (screenX < -2 || screenX > SCREEN_W + 2) continue;
        if (screenY < -2 || screenY > SCREEN_H + 2) continue;
        if (inFire)
            SDL_SetRenderDrawColor(gs->renderer, 255, 30, 30, 230);   /* Rouge horreur     */
        else
            SDL_SetRenderDrawColor(gs->renderer, 255, 255, 255, 200); /* Blanc étoilé      */
        int sz = gs->stars[i].size + 2;
        SDL_Rect sr = {screenX, screenY, sz, sz};
        SDL_RenderFillRect(gs->renderer, &sr);
    }
}

/**
 * renderCampfires — Dessine les feux de camping avec un halo lumineux.
 *
 * Pour chaque feu visible :
 *  1. Halo : 8 rectangles concentriques orange semi-transparents
 *     (simulant la lumière diffuse du feu)
 *  2. Sprite : frame d'animation courante du feu
 */
void renderCampfires(GameState *gs) {
    int sx = gs->shakeOffsetX;
    int sy = gs->shakeOffsetY;
    for (int i = 0; i < MAX_CAMPFIRES; i++) {
        if (!gs->campfires[i].active) continue;
        if (!isVisible(gs->campfires[i].rect, gs->camera)) continue;
        SDL_Rect dst = worldToScreen(gs->campfires[i].rect, gs->camera, sx, sy);

        /* Halo lumineux : h couches, chacune plus grande et plus transparente */
        SDL_SetRenderDrawBlendMode(gs->renderer, SDL_BLENDMODE_BLEND);
        for (int h = 8; h > 0; h--) {
            Uint8 a = (Uint8)(h * 5);                         /* Opacité décroissante  */
            SDL_SetRenderDrawColor(gs->renderer, 255, 120, 0, a);
            SDL_Rect halo = {dst.x - h*5, dst.y - h*5, dst.w + h*10, dst.h + h*10};
            SDL_RenderFillRect(gs->renderer, &halo);
        }
        /* Sprite animé du feu */
        SDL_RenderCopy(gs->renderer, gs->fireTex[gs->campfires[i].frame], NULL, &dst);
    }
}

/**
 * renderStaticObjects — Dessine la voiture, maisons, rochers, murs et arbres.
 *
 * Tous les objets sont filtrés par isVisible avant d'être rendus.
 * Pour les murs, une src de 80×80 est utilisée car la texture est un tile
 * vertical complet (hauteur MAP_H) mais on n'en affiche qu'un segment de 80 px.
 */
void renderStaticObjects(GameState *gs) {
    int sx = gs->shakeOffsetX;
    int sy = gs->shakeOffsetY;

    /* Voiture (objet unique) */
    if (gs->car.active && isVisible(gs->car.rect, gs->camera)) {
        SDL_Rect dst = worldToScreen(gs->car.rect, gs->camera, sx, sy);
        SDL_RenderCopy(gs->renderer, gs->carTex, NULL, &dst);
    }

    /* Maisons */
    for (int i = 0; i < MAX_HOUSES; i++) {
        if (!gs->houses[i].active || !isVisible(gs->houses[i].rect, gs->camera)) continue;
        SDL_Rect dst = worldToScreen(gs->houses[i].rect, gs->camera, sx, sy);
        SDL_RenderCopy(gs->renderer, gs->houseTex, NULL, &dst);
    }

    /* Rochers */
    for (int i = 0; i < MAX_ROCKS; i++) {
        if (!gs->rocks[i].active || !isVisible(gs->rocks[i].rect, gs->camera)) continue;
        SDL_Rect dst = worldToScreen(gs->rocks[i].rect, gs->camera, sx, sy);
        SDL_RenderCopy(gs->renderer, gs->rockTex, NULL, &dst);
    }

    /* Murs (tile de 80×80 extrait du sprite vertical complet) */
    for (int i = 0; i < MAX_WALLS; i++) {
        if (!gs->walls[i].active || !isVisible(gs->walls[i].rect, gs->camera)) continue;
        SDL_Rect dst = worldToScreen(gs->walls[i].rect, gs->camera, sx, sy);
        SDL_Rect src = {0, 0, 80, 80};   /* On ne prend que les 80 premiers px de hauteur */
        SDL_RenderCopy(gs->renderer, gs->wallTex, &src, &dst);
    }

    /* Arbres (dessinés en dernier pour passer par-dessus les autres) */
    for (int i = 0; i < MAX_TREES; i++) {
        if (!gs->trees[i].active || !isVisible(gs->trees[i].rect, gs->camera)) continue;
        SDL_Rect dst = worldToScreen(gs->trees[i].rect, gs->camera, sx, sy);
        SDL_RenderCopy(gs->renderer, gs->treeTex, NULL, &dst);
    }
}

/**
 * renderPlayer — Dessine le joueur et l'indicateur de cri.
 *
 * La texture est flippée horizontalement quand facingRight == 0.
 * Indicateur de cri : rectangle rouge clignotant au-dessus du joueur
 * (toutes les 150 ms, alterne visible/invisible).
 */
void renderPlayer(GameState *gs) {
    SDL_Rect dst = {
        (int)gs->player.x - gs->camera.x + gs->shakeOffsetX,
        (int)gs->player.y - gs->camera.y + gs->shakeOffsetY,
        gs->player.w, gs->player.h
    };
    /* SDL_FLIP_HORIZONTAL inverse la texture si le joueur regarde à gauche */
    SDL_RendererFlip flip = gs->player.facingRight ? SDL_FLIP_NONE : SDL_FLIP_HORIZONTAL;
    SDL_RenderCopyEx(gs->renderer, gs->playerTex, NULL, &dst, 0, NULL, flip);

    /* Indicateur rouge clignotant au-dessus du joueur quand il crie */
    if (gs->player.isScreaming) {
        Uint32 t = SDL_GetTicks();
        if ((t / 150) % 2 == 0) {       /* Clignotement : visible 150 ms / invisible 150 ms */
            SDL_SetRenderDrawColor(gs->renderer, 255, 0, 0, 180);
            SDL_Rect ind = {dst.x, dst.y - 12, dst.w, 8};
            SDL_RenderFillRect(gs->renderer, &ind);
        }
    }
}

/**
 * renderMinimap — Génère et affiche la minimap complète.
 *
 * Technique off-screen rendering :
 *  1. SDL_SetRenderTarget → renderTex : tout le contenu minimap y est dessiné
 *  2. Fond, étoiles, feux, arbres, rochers, maisons, voiture, joueur, bordure
 *  3. SDL_SetRenderTarget → NULL : retour à l'écran principal
 *  4. Copie de renderTex à sa position finale (avec shake)
 *
 * Les coordonnées monde sont converties en coordonnées minimap via les facteurs scx/scy.
 * Tailles minimales garanties pour chaque élément (sinon trop petit à voir).
 */
void renderMinimap(GameState *gs) {
    float scx = (float)MINIMAP_W / MAP_W;   /* Facteur d'échelle X monde→minimap */
    float scy = (float)MINIMAP_H / MAP_H;   /* Facteur d'échelle Y monde→minimap */
    int inFire = gs->player.inFire;

    /* --- Rendu dans la texture off-screen --- */
    SDL_SetRenderTarget(gs->renderer, gs->minimap.renderTex);
    SDL_SetRenderDrawColor(gs->renderer, 8, 25, 6, 220);
    SDL_RenderClear(gs->renderer);

    /* Fond vert sombre */
    SDL_RenderCopy(gs->renderer, gs->minimap.bgTexture, NULL, NULL);

    /* Étoiles : blanches ou rouges selon l'état du joueur */
    SDL_SetRenderDrawBlendMode(gs->renderer, SDL_BLENDMODE_BLEND);
    for (int i = 0; i < MAX_STARS; i++) {
        int mx = (int)(gs->stars[i].x * scx);
        int my = (int)(gs->stars[i].y * scy);
        if (mx < 0 || mx >= MINIMAP_W || my < 0 || my >= MINIMAP_H) continue;
        if (inFire)
            SDL_SetRenderDrawColor(gs->renderer, 255, 30, 30, 200);
        else
            SDL_SetRenderDrawColor(gs->renderer, 255, 255, 255, 180);
        SDL_Rect msr = {mx, my, 2, 2};
        SDL_RenderFillRect(gs->renderer, &msr);
    }

    /* Feux de camping (petits sprites à l'échelle minimap) */
    for (int i = 0; i < MAX_CAMPFIRES; i++) {
        if (!gs->campfires[i].active) continue;
        SDL_Rect dst = {
            (int)(gs->campfires[i].rect.x * scx),
            (int)(gs->campfires[i].rect.y * scy),
            (int)(gs->campfires[i].rect.w * scx) + 2,
            (int)(gs->campfires[i].rect.h * scy) + 2
        };
        if (dst.w < 2) dst.w = 2;   /* Taille minimale pour être visible */
        if (dst.h < 2) dst.h = 2;
        SDL_RenderCopy(gs->renderer, gs->fireTex[gs->campfires[i].frame], NULL, &dst);
    }

    /* Arbres */
    for (int i = 0; i < MAX_TREES; i++) {
        if (!gs->trees[i].active) continue;
        SDL_Rect dst = {
            (int)(gs->trees[i].rect.x * scx),
            (int)(gs->trees[i].rect.y * scy),
            (int)(gs->trees[i].rect.w * scx) + 1,
            (int)(gs->trees[i].rect.h * scy) + 1
        };
        if (dst.w < 3) dst.w = 3;
        if (dst.h < 4) dst.h = 4;
        SDL_RenderCopy(gs->renderer, gs->treeTex, NULL, &dst);
    }

    /* Rochers */
    for (int i = 0; i < MAX_ROCKS; i++) {
        if (!gs->rocks[i].active) continue;
        SDL_Rect dst = {
            (int)(gs->rocks[i].rect.x * scx),
            (int)(gs->rocks[i].rect.y * scy),
            (int)(gs->rocks[i].rect.w * scx) + 1,
            (int)(gs->rocks[i].rect.h * scy) + 1
        };
        if (dst.w < 3) dst.w = 3;
        if (dst.h < 2) dst.h = 2;
        SDL_RenderCopy(gs->renderer, gs->rockTex, NULL, &dst);
    }

    /* Maisons */
    for (int i = 0; i < MAX_HOUSES; i++) {
        if (!gs->houses[i].active) continue;
        SDL_Rect dst = {
            (int)(gs->houses[i].rect.x * scx),
            (int)(gs->houses[i].rect.y * scy),
            (int)(gs->houses[i].rect.w * scx) + 2,
            (int)(gs->houses[i].rect.h * scy) + 2
        };
        if (dst.w < 6) dst.w = 6;
        if (dst.h < 6) dst.h = 6;
        SDL_RenderCopy(gs->renderer, gs->houseTex, NULL, &dst);
    }

    /* Voiture */
    if (gs->car.active) {
        SDL_Rect dst = {
            (int)(gs->car.rect.x * scx),
            (int)(gs->car.rect.y * scy),
            (int)(gs->car.rect.w * scx) + 2,
            (int)(gs->car.rect.h * scy) + 2
        };
        if (dst.w < 5) dst.w = 5;
        if (dst.h < 3) dst.h = 3;
        SDL_RenderCopy(gs->renderer, gs->carTex, NULL, &dst);
    }

    /* Joueur : affiché avec son vrai sprite, agrandi (10×16 px sur la minimap) */
    {
        int pw = 10;   /* Largeur du joueur sur la minimap */
        int ph = 16;   /* Hauteur du joueur sur la minimap */
        SDL_Rect dst = {
            (int)(gs->player.x * scx) - pw / 2,
            (int)(gs->player.y * scy) - ph / 2,
            pw, ph
        };
        SDL_RendererFlip flip = gs->player.facingRight ? SDL_FLIP_NONE : SDL_FLIP_HORIZONTAL;
        SDL_RenderCopyEx(gs->renderer, gs->playerTex, NULL, &dst, 0, NULL, flip);
    }

    /* Bordure grise autour de la minimap */
    SDL_SetRenderDrawColor(gs->renderer, 80, 80, 80, 255);
    SDL_Rect border = {0, 0, MINIMAP_W, MINIMAP_H};
    SDL_RenderDrawRect(gs->renderer, &border);

    /* --- Retour au renderer principal (écran) --- */
    SDL_SetRenderTarget(gs->renderer, NULL);

    /* Position finale sur l'écran avec shake */
    int mmX = MINIMAP_X + gs->shakeOffsetX;
    int mmY = MINIMAP_Y + gs->shakeOffsetY;

    /* Fond noir légèrement débordant autour de la minimap (bordure) */
    SDL_SetRenderDrawColor(gs->renderer, 0, 0, 0, 180);
    SDL_Rect bgBorder = {mmX - 2, mmY - 2, MINIMAP_W + 4, MINIMAP_H + 4};
    SDL_RenderFillRect(gs->renderer, &bgBorder);

    /* Copie finale de la minimap complète vers l'écran */
    SDL_Rect mmDst = {mmX, mmY, MINIMAP_W, MINIMAP_H};
    SDL_RenderCopy(gs->renderer, gs->minimap.renderTex, NULL, &mmDst);
}

/**
 * renderFrame — Orchestre tout le rendu d'une frame.
 *
 * Ordre de dessin (painters algorithm, du plus loin au plus proche) :
 *  1. Effacement de l'écran (noir)
 *  2. Fond de forêt
 *  3. Étoiles tombantes
 *  4. Feux de camping (avec halos)
 *  5. Objets statiques (voiture, maisons, rochers, murs, arbres)
 *  6. Joueur
 *  7. Minimap (par-dessus tout, toujours visible)
 *  8. Vignette horreur (12 rectangles noirs semi-transparents aux bords)
 *  9. SDL_RenderPresent : affichage du frame buffer
 */
void renderFrame(GameState *gs) {
    SDL_SetRenderDrawColor(gs->renderer, 0, 0, 0, 255);
    SDL_RenderClear(gs->renderer);

    renderBackground(gs);
    renderStars(gs);
    renderCampfires(gs);
    renderStaticObjects(gs);
    renderPlayer(gs);
    renderMinimap(gs);

    /* Vignette horreur : 12 rectangles noirs concentriques, de plus en plus opaques vers l'intérieur */
    SDL_SetRenderDrawBlendMode(gs->renderer, SDL_BLENDMODE_BLEND);
    for (int i = 0; i < 12; i++) {
        Uint8 a = (Uint8)(i * 10);    /* Opacité croissante vers le bord (0 au centre → 110 aux bords) */
        SDL_SetRenderDrawColor(gs->renderer, 0, 0, 0, a);
        SDL_Rect v = {i, i, SCREEN_W - i*2, SCREEN_H - i*2};
        SDL_RenderDrawRect(gs->renderer, &v);
    }

    SDL_RenderPresent(gs->renderer);  /* Affiche le frame buffer terminé */
}


/* =========================================================
 *  BOUCLE PRINCIPALE DU JEU
 * ========================================================= */

/**
 * gameLoop — Boucle while(running) : traite les événements, met à jour, rend.
 *
 * Contrôle du framerate :
 *   frameDelay = 1000/FPS = ~16 ms par frame (60 FPS)
 *   Si la frame s'est terminée plus vite → SDL_Delay pour atteindre le délai cible
 *   (Pas de rattrapage de frame ni de delta-time : boucle à frame rate fixe)
 *
 * Ordre d'update (doit être respecté pour la cohérence) :
 *   1. Input (événements SDL)
 *   2. Joueur (déplacement + collisions)
 *   3. Caméra (centrée sur le joueur mis à jour)
 *   4. Feux (animation)
 *   5. Collision feu (après update joueur et feux)
 *   6. Minimap (position joueur)
 *   7. Shake (dépend de inFire mis à jour au step 5)
 *   8. Étoiles (tombée)
 *   9. Rendu
 */
void gameLoop(GameState *gs) {
    Uint32 frameDelay = 1000 / FPS;   /* Durée cible d'une frame en ms */
    SDL_Event e;

    while (gs->running) {
        Uint32 frameStart = SDL_GetTicks();

        /* Traitement de tous les événements en attente */
        while (SDL_PollEvent(&e))
            handleInput(gs, &e);

        /* Mise à jour de la logique */
        updatePlayer(gs);
        updateCamera(gs);
        updateCampfires(gs);
        checkFireCollision(gs);
        updateMinimap(gs);
        updateShake(gs);
        updateStars(gs);

        /* Rendu de la frame */
        renderFrame(gs);

        /* Limitation du framerate : attend si la frame a été trop rapide */
        Uint32 elapsed = SDL_GetTicks() - frameStart;
        if (elapsed < frameDelay)
            SDL_Delay(frameDelay - elapsed);
    }
}


/* =========================================================
 *  NETTOYAGE ET LIBÉRATION DES RESSOURCES
 * ========================================================= */

/**
 * cleanupSDL — Libère toutes les ressources SDL allouées pendant le jeu.
 *
 * Ordre important :
 *  1. Arrêt des sons (avant de libérer les ressources audio)
 *  2. Libération des ressources audio (chunks, musique, fermeture mixer)
 *  3. Destruction des textures (chacune doit être détruite individuellement)
 *  4. Destruction du renderer (libère les ressources GPU)
 *  5. Destruction de la fenêtre
 *  6. SDL_Quit (ferme tous les sous-systèmes SDL)
 *
 * Ne pas inverser renderer/window : le renderer doit être détruit avant la fenêtre.
 */
void cleanupSDL(GameState *gs) {
    /* Arrêt des sons actifs */
    Mix_HaltChannel(2);   /* Arrêt du cri (canal 2) */

    /* Libération audio */
    if (gs->bgMusic)     { Mix_HaltMusic(); Mix_FreeMusic(gs->bgMusic); }
    if (gs->screamSound) Mix_FreeChunk(gs->screamSound);
    if (gs->stepSound)   Mix_FreeChunk(gs->stepSound);
    Mix_CloseAudio();

    /* Destruction des textures */
    SDL_DestroyTexture(gs->bgTexture);
    SDL_DestroyTexture(gs->playerTex);
    SDL_DestroyTexture(gs->treeTex);
    SDL_DestroyTexture(gs->houseTex);
    SDL_DestroyTexture(gs->rockTex);
    SDL_DestroyTexture(gs->carTex);
    SDL_DestroyTexture(gs->wallTex);
    SDL_DestroyTexture(gs->minimapBgTex);
    SDL_DestroyTexture(gs->playerDotTex);
    if (gs->minimap.renderTex) SDL_DestroyTexture(gs->minimap.renderTex);
    for (int i = 0; i < NUM_FIRE_FRAMES; i++)
        SDL_DestroyTexture(gs->fireTex[i]);

    /* Destruction du renderer puis de la fenêtre (cet ordre est obligatoire) */
    SDL_DestroyRenderer(gs->renderer);
    SDL_DestroyWindow(gs->window);
    SDL_Quit();
}
