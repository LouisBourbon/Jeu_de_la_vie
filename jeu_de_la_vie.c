#include <stdio.h> /* la seule bibliotheque utilisee */

/* ============================================================
   JEU DE LA VIE - version simple (niveau debutant)
   - la map est un tableau 2D reserve en dur de taille MAX x MAX
     (pas besoin de malloc : on prend le maximum a la compilation)
   - l'utilisateur choisit ensuite la taille reelle n x m (n, m <= MAX)
   - une seule bibliotheque : stdio.h (printf, scanf, getchar, putchar)
   ============================================================ */

#define MAX 100 /* taille maximale de la map */

char map[MAX][MAX];   /* la map : 1 = cellule vivante (#), 0 = morte (.) */
char copie[MAX][MAX]; /* copie servant a calculer la generation suivante */
int n = 30, m = 30;    /* taille choisie de la map : n lignes, m colonnes */
int forme = 0;        /* forme choisie : 0 a 4 */

/* --- nombre aleatoire "maison" ---------------------------------
   rand() est dans stdlib.h qu'on n'a pas le droit d'inclure,
   donc on fabrique un petit generateur : a chaque appel,
   "graine" est modifiee et on renvoie un nombre entre 0 et 32767 */
unsigned long graine = 1;

unsigned long alea(void)
{
    graine = graine * 1103515245UL + 12345UL;
    return (graine >> 16) % 32768;
}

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

/* --- affiche la map a l'ecran --- */
void afficher(int generation)
{
    int i, j, vivantes = 0;
    printf("\033[2J\033[H"); /* efface l'ecran : simple texte envoye par printf */
    printf("=== JEU DE LA VIE === generation %d | map %d x %d | forme : %s\n",
           generation, n, m, NOMS[forme]);
    for (i = 0; i < n; i++) {
        for (j = 0; j < m; j++) {
            putchar(map[i][j] ? '#' : '.');
            vivantes += map[i][j];
        }
        putchar('\n');
    }
    printf("Cellules vivantes : %d\n", vivantes);
}

/* --- compte les voisins vivants autour de la case (i, j) --- */
int voisins(int i, int j)
{
    int c = 0, di, dj, ni, nj;
    for (di = -1; di <= 1; di++)
        for (dj = -1; dj <= 1; dj++) {
            if (di == 0 && dj == 0)
                continue; /* la case elle-meme ne compte pas */
            ni = i + di;
            nj = j + dj;
            if (ni >= 0 && ni < n && nj >= 0 && nj < m) /* hors de la map = morte */
                c += map[ni][nj];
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
            map[i][j] = (alea() % 4 == 0);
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

/* --- la simulation : map aleatoire + forme au centre, puis on avance --- */
void simulation(void)
{
    int gen = 0, c, d;
    remplir_aleatoire();
    printf("Placement aleatoire : environ 1 cellule sur 4 est vivante.\n");
    placer_forme();
    while (1) {
        afficher(gen);
        printf("\n[Entree] = generation suivante   [q] = arreter\n");
        c = getchar();
        while ((d = getchar()) != '\n' && d != EOF)
            ;
        if (c == 'q' || c == 'Q' || c == EOF)
            break;
        generation_suivante();
        gen++;
    }
}

int main(void)
{
    int choix, i;
    graine = (unsigned long)(size_t)&choix; /* graine différente à chaque exécution */
    if (graine == 0)
        graine = 1;
    while (1) {
        printf("\n===== JEU DE LA VIE =====\n");
        printf("Map : %d x %d   Forme : %s\n", n, m, NOMS[forme]);
        printf("1. Choisir la taille de la map\n");
        printf("2. Choisir la forme (5 formes)\n");
        printf("3. Lancer la simulation (points aleatoires)\n");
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
