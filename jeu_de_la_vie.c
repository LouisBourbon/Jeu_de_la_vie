#include <stdio.h>

/*
 * Jeu de la vie de Conway.
 * Une seule bibliotheque est incluse : <stdio.h>.
 * size_t et NULL sont fournis par <stdio.h> ; les prototypes de
 * malloc/free/exit (fonctions de la bibliotheque C standard) sont
 * redeclares manuellement ci-dessous pour eviter tout autre #include.
 */
extern void *malloc(size_t n);
extern void free(void *p);
extern void exit(int status);

#define NB_FORMES  5
#define TAILLE_MIN 5
#define TAILLE_MAX 80

/* ---------------- generateur pseudo-aleatoire maison ---------------- */

static unsigned long graine = 1;

static void init_aleatoire(void)
{
    int x;
    unsigned long a = (unsigned long)(size_t)&x; /* varie d'une execution a l'autre */
    graine = (a != 0) ? a : 88172645463325252UL;
}

static unsigned long aleatoire(void)
{
    graine = graine * 1103515245UL + 12345UL;
    return (graine >> 16) & 0x7FFFFFFFUL;
}

/* ---------------- les 5 formes (motifs en chaines de caracteres) ---------------- */

static const char *MOTIF_BLOC[] = {
    "##",
    "##",
    NULL
};

static const char *MOTIF_CLIGNOTANT[] = {
    "###",
    NULL
};

static const char *MOTIF_PLANEUR[] = {
    ".#.",
    "..#",
    "###",
    NULL
};

static const char *MOTIF_PULSAR[] = {
    "..###...###..",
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
    "..###...###..",
    NULL
};

static const char *MOTIF_CANON[] = {
    "........................#",
    "......................#.#",
    "............##......##............##",
    "...........#...#....##............##",
    "##.........#.....#...##",
    "##.........#...#.#....#.#",
    "...........#.....#.......#",
    "............#...#",
    ".............##",
    NULL
};

typedef struct {
    const char *nom;
    const char **motif;
} Forme;

static const Forme FORMES[NB_FORMES] = {
    { "Bloc (forme stable)",                    MOTIF_BLOC },
    { "Clignotant (oscillateur, periode 2)",    MOTIF_CLIGNOTANT },
    { "Planeur (vaisseau qui se deplace)",      MOTIF_PLANEUR },
    { "Pulsar (oscillateur, periode 3)",        MOTIF_PULSAR },
    { "Canon a planeurs de Gosper",             MOTIF_CANON }
};

static int hauteur_motif(const char **motif)
{
    int h = 0;
    while (motif[h] != NULL)
        h++;
    return h;
}

static int largeur_motif(const char **motif)
{
    int l = 0, i, t;
    for (i = 0; motif[i] != NULL; i++) {
        t = 0;
        while (motif[i][t] != '\0')
            t++;
        if (t > l)
            l = t;
    }
    return l;
}

/* ---------------- gestion de la grille (allocation dynamique) ---------------- */

static int **allouer_grille(int n, int m)
{
    int **g;
    int i, k;
    g = (int **)malloc((size_t)n * sizeof(int *));
    if (g == NULL)
        return NULL;
    for (i = 0; i < n; i++) {
        g[i] = (int *)malloc((size_t)m * sizeof(int));
        if (g[i] == NULL) {
            for (k = 0; k < i; k++)
                free(g[k]);
            free(g);
            return NULL;
        }
    }
    return g;
}

static void liberer_grille(int **g, int n)
{
    int i;
    if (g == NULL)
        return;
    for (i = 0; i < n; i++)
        free(g[i]);
    free(g);
}

/* ---------------- regles du jeu de la vie ---------------- */

static int compter_voisins(int **g, int n, int m, int i, int j)
{
    int c = 0, di, dj, ni, nj;
    for (di = -1; di <= 1; di++) {
        for (dj = -1; dj <= 1; dj++) {
            if (di == 0 && dj == 0)
                continue;
            ni = i + di;
            nj = j + dj;
            if (ni >= 0 && ni < n && nj >= 0 && nj < m && g[ni][nj])
                c++;
        }
    }
    return c;
}

static void generation_suivante(int **src, int **dst, int n, int m)
{
    int i, j, v;
    for (i = 0; i < n; i++) {
        for (j = 0; j < m; j++) {
            v = compter_voisins(src, n, m, i, j);
            if (src[i][j])
                dst[i][j] = (v == 2 || v == 3) ? 1 : 0; /* survie */
            else
                dst[i][j] = (v == 3) ? 1 : 0;            /* naissance */
        }
    }
}

/* ---------------- placement initial ---------------- */

static void remplir_aleatoire(int **g, int n, int m)
{
    int i, j;
    for (i = 0; i < n; i++)
        for (j = 0; j < m; j++)
            g[i][j] = (aleatoire() % 4 == 0) ? 1 : 0; /* environ 25 % de vivantes */
}

static void placer_forme(int **g, int n, int m, int indice)
{
    const char **motif = FORMES[indice].motif;
    int h = hauteur_motif(motif);
    int l = largeur_motif(motif);
    int y0, x0, i, j;
    if (h > n || l > m) {
        printf("La forme \"%s\" (%dx%d) ne tient pas dans une grille %dx%d : elle n'est pas placee.\n",
               FORMES[indice].nom, h, l, n, m);
        return;
    }
    y0 = (n - h) / 2;
    x0 = (m - l) / 2;
    for (i = 0; i < h; i++)
        for (j = 0; motif[i][j] != '\0'; j++)
            if (motif[i][j] == '#')
                g[y0 + i][x0 + j] = 1;
    printf("Forme \"%s\" placee au centre de la grille.\n", FORMES[indice].nom);
}

/* ---------------- affichage et entrees ---------------- */

static int afficher_grille(int **g, int n, int m, long gen, int forme)
{
    int i, j, vivantes = 0;
    printf("\033[2J\033[H"); /* efface l'ecran : simple sequence texte envoyee avec printf */
    printf("=== JEU DE LA VIE === generation %ld | grille %dx%d | forme : %s\n",
           gen, n, m, FORMES[forme].nom);
    for (i = 0; i < n; i++) {
        for (j = 0; j < m; j++) {
            putchar(g[i][j] ? '#' : '.');
            if (g[i][j])
                vivantes++;
        }
        putchar('\n');
    }
    printf("Cellules vivantes : %d\n", vivantes);
    return vivantes;
}

static int attendre(void)
{
    char ligne[16];
    printf("\n[Entree] = generation suivante    [q] = arreter la simulation\n> ");
    if (fgets(ligne, sizeof ligne, stdin) == NULL)
        return 0;
    return !(ligne[0] == 'q' || ligne[0] == 'Q');
}

static int lire_entier(const char *message, int min, int max)
{
    char ligne[64];
    int val;
    for (;;) {
        printf("%s", message);
        if (fgets(ligne, sizeof ligne, stdin) == NULL) {
            printf("\nFin de saisie.\n");
            exit(0);
        }
        if (sscanf(ligne, "%d", &val) == 1 && val >= min && val <= max)
            return val;
        printf("Valeur invalide : entrez un nombre entre %d et %d.\n", min, max);
    }
}

static int choisir_forme(void)
{
    int i;
    printf("\n--- Formes disponibles ---\n");
    for (i = 0; i < NB_FORMES; i++)
        printf("%d. %s\n", i + 1, FORMES[i].nom);
    return lire_entier("Numero de la forme : ", 1, NB_FORMES) - 1;
}

/* ---------------- simulation ---------------- */

static void lancer_simulation(int n, int m, int forme)
{
    int **g, **tmp, **aux;
    long gen = 0;
    int vivantes;
    g = allouer_grille(n, m);
    tmp = allouer_grille(n, m);
    if (g == NULL || tmp == NULL) {
        printf("Allocation de la grille %dx%d impossible.\n", n, m);
        liberer_grille(g, n);
        liberer_grille(tmp, n);
        return;
    }
    remplir_aleatoire(g, n, m);
    printf("\nPlacement aleatoire effectue (environ 25 %% de cellules vivantes).\n");
    placer_forme(g, n, m, forme);
    for (;;) {
        vivantes = afficher_grille(g, n, m, gen, forme);
        if (vivantes == 0) {
            printf("\nPlus aucune cellule vivante : la simulation s'arrete.\n");
            break;
        }
        if (!attendre())
            break;
        generation_suivante(g, tmp, n, m);
        aux = g; g = tmp; tmp = aux;
        gen++;
    }
    liberer_grille(g, n);
    liberer_grille(tmp, n);
    printf("Simulation terminee apres %ld generation(s). Retour au menu.\n", gen);
}

/* ---------------- menu principal ---------------- */

int main(void)
{
    int n = 30, m = 30;
    int forme = 0;
    int choix;
    init_aleatoire();
    for (;;) {
        printf("\n========== JEU DE LA VIE ==========\n");
        printf("Taille du tableau : %d lignes x %d colonnes\n", n, m);
        printf("Forme choisie    : %s\n", FORMES[forme].nom);
        printf("-----------------------------------\n");
        printf("1. Choisir la taille du tableau\n");
        printf("2. Choisir la forme (%d formes disponibles)\n", NB_FORMES);
        printf("3. Lancer la simulation (placement aleatoire des points)\n");
        printf("4. Quitter\n");
        choix = lire_entier("Votre choix : ", 1, 4);
        if (choix == 1) {
            n = lire_entier("Nombre de lignes   (5 a 80) : ", TAILLE_MIN, TAILLE_MAX);
            m = lire_entier("Nombre de colonnes (5 a 80) : ", TAILLE_MIN, TAILLE_MAX);
        } else if (choix == 2) {
            forme = choisir_forme();
        } else if (choix == 3) {
            lancer_simulation(n, m, forme);
        } else {
            printf("Au revoir !\n");
            return 0;
        }
    }
}
