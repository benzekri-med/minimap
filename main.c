/* =========================================================
 *  main.c — Point d'entrée du jeu "Silent Forest - Horror"
 *
 *  Ce fichier est volontairement minimaliste : il ne fait
 *  qu'orchestrer les grandes étapes du jeu en appelant
 *  les fonctions définies dans game.c.
 *
 *  Architecture modulaire :
 *    main.c  → point d'entrée, séquencement
 *    game.h  → structures et prototypes
 *    game.c  → toute l'implémentation
 * ========================================================= */

#include "game.h"   /* Inclut les structures, prototypes et bibliothèques */

/**
 * main — Fonction principale du programme.
 *
 * Les paramètres argc/argv sont ignorés (aucun argument en ligne de commande),
 * mais doivent être déclarés pour la conformité avec le standard SDL2
 * (SDL_main redéfinit main sur certaines plateformes Windows).
 *
 * Séquence de démarrage :
 *  1. Déclaration de l'état global du jeu (GameState sur la pile)
 *  2. Initialisation SDL (fenêtre, renderer, textures, joueur)
 *  3. Chargement des sons WAV
 *  4. Construction du monde (placement des objets)
 *  5. Initialisation de la minimap
 *  6. Lancement de la boucle de jeu (bloquant jusqu'à la fin)
 *  7. Nettoyage des ressources
 *  8. Retour 0 (succès)
 *
 * @param argc  Nombre d'arguments (ignoré)
 * @param argv  Tableau d'arguments (ignoré)
 * @return      0 si tout s'est bien passé, 1 en cas d'erreur d'initialisation
 */
int main(int argc, char *argv[]) {
    (void)argc; (void)argv;   /* Silence les avertissements "unused parameter" */

    GameState gs;   /* Structure principale : contient tout l'état du jeu */

    /* --- Initialisation SDL --- */
    /* Crée la fenêtre, le renderer, génère toutes les textures procédurales,
       initialise le joueur au centre de la map et distribue les étoiles. */
    if (!initSDL(&gs)) {
        fprintf(stderr, "Erreur initialisation SDL\n");
        return 1;   /* Échec fatal : impossible de continuer */
    }

    /* --- Chargement des sons --- */
    /* Charge les fichiers WAV depuis le répertoire courant et lance la musique de fond. */
    loadSounds(&gs);

    /* --- Construction du monde --- */
    /* Place feux de camping, maisons, voiture, rochers, murs et arbres dans la map. */
    populateWorld(&gs);

    /* --- Initialisation de la minimap --- */
    /* Crée la texture off-screen pour le rendu de la minimap. */
    initMinimap(&gs);

    /* --- Boucle de jeu principale --- */
    /* Tourne en boucle à ~60 FPS jusqu'à ce que gs.running passe à 0
       (fermeture de fenêtre ou touche Échap). */
    gameLoop(&gs);

    /* --- Nettoyage des ressources --- */
    /* Libère toutes les textures, sons, renderer, fenêtre et appelle SDL_Quit. */
    cleanupSDL(&gs);

    return 0;   /* Programme terminé normalement */
}
