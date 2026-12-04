#include <stdio.h>
#include <stdlib.h> /* autorisee ici : elle fournit rand() et srand() */

/* ============================================================
   JEU DE LA VIE - version simple (niveau debutant)
   - deux bibliotheques uniquement : stdio.h et stdlib.h
   - la map est un tableau 2D reserve en dur de taille MAX x MAX
   - l'utilisateur choisit la taille reelle n x m (n, m <= MAX)
   - les bords sont "relies" (style Pac-Man) : on utilise le modulo,
     une cellule qui sort par la droite rentre par la gauche, etc.
   - la simulation tourne en boucle toute seule, sans limite de
     generation (Ctrl+C pour arreter)
   - affichage simple, sans aucun code special (fonctionne partout,
     y compris CLion) : le tableau #/. est affiche UNE SEULE FOIS et
     reste en place ; ensuite chaque generation n'affiche plus que
     son numero et le nombre de cellules vivantes
   ============================================================ */

#define MAX 100         /* taille maximale de la map */
#define DELAI 200000000L /* attente entre 2 generations : boucle vide,
                            augmente DELAI pour ralentir, diminue pour accelerer */

char map[MAX][MAX];   /* la map : 1 = vivante (#), 0 = morte (.) */
char copie[MAX][MAX]; /* copie servant a calculer la generation suivante */
int n = 30, m = 30;    /* taille choisie de la map : n lignes, m colonnes */
int forme = 0;        /* forme choisie : 0 a 4 */

/* --- les 5 formes, dessinees ligne par ligne : '#' = vivante --- */

const char *bloc[]       = { "##", "##", 0 };
const char *clignotant[] = { "###", 0 };
const char *planeur[]    = { ".#.", "..#", "###", 0 };
const char *pulsar[]     = { "..###...###..",
                             ".............",
                             "#....#.#....#",
                             "#....#.#....#",
                             "#....#.#....#",
                             "..###...###..",
                             ".............",
                             "..###...###..",
                             "#....#.#....#",
                             "#....#.#....#",
                             "#....#.#....#",
                             ".............",
                             "..###...###..", 0 };
const char *canon[]      = { "........................#",
                             "......................#.#",
                             "............##......##............##",
                             "...........#...#....##............##",
                             "##.........#.....#...##",
                             "##.........#...#.#....#.#",
                             "...........#.....#.......#",
                             "............#...#",
                             ".............##", 0 };

const char **FORMES[5] = { bloc, clignotant, planeur, pulsar, canon };
const char  *NOMS[5]   = { "Bloc", "Clignotant", "Planeur", "Pulsar", "Canon a planeurs" };

/* --- affiche le tableau (# = vivante, . = morte) ---
   appelee UNE SEULE FOIS : le tableau reste ensuite fixe a l'ecran,
   on ne le recree pas a chaque generation */
void afficher_tableau(void)
{
    int i, j;
    for (i = 0; i < n; i++) {
        for (j = 0; j < m; j++)
            putchar(map[i][j] ? '#' : '.');
        putchar('\n');
    }
}

/* --- renvoie le nombre de cellules vivantes --- */
int compter_vivantes(void)
{
    int i, j, c = 0;
    for (i = 0; i < n; i++)
        for (j = 0; j < m; j++)
            c += map[i][j];
    return c;
}

/* --- petit attendre : boucle vide qui "mange" du temps ---
   (pas de sleep() sans une autre bibliotheque) */
void attendre(void)
{
    volatile long k; /* volatile : empeche le compilateur de supprimer la boucle */
    for (k = 0; k < DELAI; k++)
        ;
}

/* --- compte les 8 voisins de la case (i, j) ---
   avec le modulo, les bords sont relies : ex. la colonne m-1 a pour
   voisine la colonne 0 (style Pac-Man) */
int voisins(int i, int j)
{
    int c = 0, di, dj;
    for (di = -1; di <= 1; di++)
        for (dj = -1; dj <= 1; dj++) {
            if (di == 0 && dj == 0)
                continue; /* la case elle-meme ne compte pas */
            c += map[(i + di + n) % n][(j + dj + m) % m];
        }
    return c;
}

/* --- calcule la generation suivante dans "copie", puis recopie dans "map" --- */
void generation_suivante(void)
{
    int i, j, v;
    for (i = 0; i < n; i++)
        for (j = 0; j < m; j++) {
            v = voisins(i, j);
            if (map[i][j])
                copie[i][j] = (v == 2 || v == 3); /* vivante : survit avec 2 ou 3 voisins */
            else
                copie[i][j] = (v == 3);           /* morte : nait avec exactement 3 voisins */
        }
    for (i = 0; i < n; i++)
        for (j = 0; j < m; j++)
            map[i][j] = copie[i][j];
}

/* --- remplit la map au hasard : environ 1 case sur 4 vivante --- */
void remplir_aleatoire(void)
{
    int i, j;
    for (i = 0; i < n; i++)
        for (j = 0; j < m; j++)
            map[i][j] = (rand() % 4 == 0); /* rand() vient de stdlib.h */
}

/* --- place la forme choisie au centre de la map --- */
void placer_forme(void)
{
    const char **motif = FORMES[forme];
    int h = 0, l = 0, i, j, t, y0, x0;
    while (motif[h] != 0)
        h++;                    /* hauteur du motif */
    for (i = 0; i < h; i++) {   /* largeur du motif */
        t = 0;
        while (motif[i][t] != 0)
            t++;
        if (t > l)
            l = t;
    }
    if (h > n || l > m) {
        printf("La forme \"%s\" (%d x %d) ne tient pas dans une map %d x %d !\n",
               NOMS[forme], h, l, n, m);
        return;
    }
    y0 = (n - h) / 2; /* on centre le motif dans la map */
    x0 = (m - l) / 2;
    for (i = 0; i < h; i++)
        for (j = 0; motif[i][j] != 0; j++)
            if (motif[i][j] == '#')
                map[y0 + i][x0 + j] = 1;
    printf("Forme \"%s\" placee au centre.\n", NOMS[forme]);
}

/* --- demande un nombre entre min et max --- */
int lire_nombre(const char *message, int min, int max)
{
    int x = min, ok, c;
    do {
        printf("%s", message);
        ok = scanf("%d", &x);
        while ((c = getchar()) != '\n' && c != EOF) /* vide le reste de la ligne */
            ;
        if (ok == EOF)
            return min; /* fin de saisie (Ctrl+D) */
        if (ok != 1 || x < min || x > max)
            printf("SVP un nombre entre %d et %d.\n", min, max);
    } while (ok != 1 || x < min || x > max);
    return x;
}

/* --- la simulation : boucle automatique infinie ---
   plus besoin d'appuyer sur Entree, plus de limite de generation :
   ca tourne jusqu'a Ctrl+C */
void simulation(void)
{
    int gen = 0;
    remplir_aleatoire();
    printf("Placement aleatoire : environ 1 cellule sur 4 est vivante.\n");
    placer_forme();
    printf("La simulation tourne en boucle (Ctrl+C pour arreter).\n");
    afficher_tableau(); /* le tableau, une seule fois : il reste fixe */
    while (1) { /* la loop infinie : on avance tout seul */
        printf("generation %d | cellules vivantes : %d\n", gen, compter_vivantes());
        attendre(); /* petite pause entre 2 generations */
        generation_suivante();
        gen++;
    }
}

int main(void)
{
    int choix, i;
    srand((unsigned)(size_t)&choix); /* graine de rand() : adresse qui change a chaque execution */
    while (1) {
        printf("\n===== JEU DE LA VIE =====\n");
        printf("Map : %d x %d   Forme : %s\n", n, m, NOMS[forme]);
        printf("1. Choisir la taille de la map\n");
        printf("2. Choisir la forme (5 formes)\n");
        printf("3. Lancer la simulation (points aleatoires, boucle infinie, Ctrl+C pour arreter)\n");
        printf("4. Quitter\n");
        choix = lire_nombre("Votre choix : ", 1, 4);
        if (choix == 1) {
            n = lire_nombre("Nombre de lignes   (1 a 100) : ", 1, MAX);
            m = lire_nombre("Nombre de colonnes (1 a 100) : ", 1, MAX);
        } else if (choix == 2) {
            printf("\nFormes disponibles :\n");
            for (i = 0; i < 5; i++)
                printf("%d. %s\n", i + 1, NOMS[i]);
            forme = lire_nombre("Numero de la forme : ", 1, 5) - 1;
        } else if (choix == 3) {
            simulation();
        } else {
            printf("Au revoir !\n");
            return 0;
        }
    }
}
