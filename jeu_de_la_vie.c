#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define MAX 500

int grille[MAX][MAX], suivante[MAX][MAX];
int largeur, hauteur;

// Choisir une forme
void choisirForme() {
    int choix, x = largeur / 2, y = hauteur / 2;

    printf("\n1. Aleatoire\n2. Planeur\n3. Clignotant\n");
    printf("4. Crapaud\n5. Bloc\n6. Ruche\nChoix : ");
    scanf("%d", &choix);

    // Vider la grille
    for (int i = 0; i < hauteur; i++)
        for (int j = 0; j < largeur; j++)
            grille[i][j] = 0;

    switch (choix) {
        case 1:
            for (int i = 0; i < hauteur; i++)
                for (int j = 0; j < largeur; j++)grille[i][j] = rand() % 2;
            break;

        case 2: // Planeur
            grille[y][x+1] = 1;
            grille[y+1][x+2] = 1;
            grille[y+2][x] = 1;
            grille[y+2][x+1] = 1;
            grille[y+2][x+2] = 1;
            break;

        case 3: // Clignotant
            grille[y][x-1] = 1;
            grille[y][x] = 1;
            grille[y][x+1] = 1;
            break;

        case 4: // Crapaud
            grille[y][x] = grille[y][x+1] = grille[y][x+2] = 1;
            grille[y+1][x-1] = grille[y+1][x] = grille[y+1][x+1] = 1;
            break;

        case 5: // Bloc
            grille[y][x] = grille[y][x+1] = 1;
            grille[y+1][x] = grille[y+1][x+1] = 1;
            break;

        case 6: // Ruche
            grille[y][x] = grille[y][x+1] = 1;
            grille[y+1][x-1] = grille[y+1][x+2] = 1;
            grille[y+2][x] = grille[y+2][x+1] = 1;
            break;

        default:
            printf("Choix invalide !\n");
            break;
    }
}

// Compter tous les voisins
int compterVoisins(int x, int y) {
    int voisins = 0;

    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++)
            if (dx != 0 || dy != 0)
                voisins += grille[(y+dy+hauteur)%hauteur][(x+dx+largeur)%largeur];

    return voisins;
}

// Calculer la generation suivante
void evolution() {
    for (int y = 0; y < hauteur; y++)
        for (int x = 0; x < largeur; x++) {
            int v = compterVoisins(x, y);

            if (grille[y][x] == 1) suivante[y][x] = (v == 2 || v == 3);
            else
                suivante[y][x] = (v == 3);
        }

    for (int y = 0; y < hauteur; y++)
        for (int x = 0; x < largeur; x++)
            grille[y][x] = suivante[y][x];
}

// Affichage de la grille
void afficher(int generation) {
    system("cls"); // clear le tableau (pour fenêtre Windows)

    printf("=== JEU DE LA VIE DE CONWAY ===\n");
    printf("Generation : %d\n\n", generation);

    for (int y = 0; y < hauteur; y++) {
        for (int x = 0; x < largeur; x++) {
            if (grille[y][x] == 1)
                printf("# ");
            else
                printf(". ");
        }
        printf("\n");
    }

    printf("\nCtrl + C pour quitter\n");
}

// Programme principal
int main() {
    srand(time(NULL));

    printf("Largeur (5 a 500) : ");
    scanf("%d", &largeur);

    printf("Hauteur (5 a 500) : ");
    scanf("%d", &hauteur);

    if (largeur < 5 || largeur > MAX ||
        hauteur < 5 || hauteur > MAX) {
        printf("Taille invalide !\n");
        return 1;
    }

    choisirForme();

    int generation = 0;

    while (1) {
        afficher(generation);
        evolution();
        generation++;

        // Pause de 0,33 seconde
        clock_t debut = clock();

        while (clock() - debut < CLOCKS_PER_SEC / 3);
    }

    return 0;
}
