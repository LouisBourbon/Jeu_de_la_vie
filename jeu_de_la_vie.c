/*
 * jeu_de_la_vie.c
 *
 * Jeu de la vie de Conway ... avec DOOM integre.
 * 100 % C (C11). Cible principale : console Windows (MinGW) :
 *     gcc jeu_de_la_vie.c -o jeu_de_la_vie.exe
 * Une variante portable (clavier + codes ANSI) est prevue hors Windows.
 *
 * Types de cellules :
 *   - MARINE    (vert)  : le joueur / les marines
 *   - DEMON     (rouge) : les demons
 *   - MORTE     (noir)  : cellule morte
 *   - EXPLOSION (jaune) : explosion / projectile
 *   - OBSTACLE  (gris)  : zone de corruption, infranchissable
 *
 * Regles speciales :
 *   - les demons se reproduisent avec suffisamment de voisins ;
 *   - les marines tirent automatiquement sur les demons proches ;
 *   - les explosions detruisent les cellules autour d'elles ;
 *   - un demon mort peut laisser une zone de corruption (obstacle) ;
 *   - les monstres generent la musique de DOOM (riff d'E1M1 en Beep) ;
 *   - fleches pour se deplacer, clic gauche pour tirer ;
 *   - a la fin du niveau, un boss apparait ;
 *   - a la mort du joueur ou a la fin du niveau, le jeu de la vie se
 *     lance : plus le nombre de monstres tues est grand, plus il y a
 *     de cellules vivantes de base, et chaque generation augmente le score.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
    #include <windows.h>
#else
    #include <unistd.h>
    #include <termios.h>
    #include <sys/types.h>
    #include <sys/select.h>
    #include <sys/time.h>
#endif

#define MAX 500

/* Types de cellules */
enum { MORTE = 0, MARINE = 1, DEMON = 2, EXPLOSION = 3, OBSTACLE = 4 };

/* Reglages du niveau DOOM et du jeu de la vie */
#define TICK_MS            90     /* duree d'un tick du niveau shooter (ms) */
#define DUREE_NIVEAU       400    /* ticks avant l'arrivee du boss (~36 s) */
#define SPAWN_DEMON        12     /* ticks entre deux apparitions de demon */
#define MAX_DEMONS         40
#define MAX_BALLES         128
#define PORTEE_MARINE      7      /* rayon du tir automatique du marine */
#define AUTO_TIR           6      /* ticks entre deux tirs automatiques */
#define HP_JOUEUR          100
#define BOSS_HP            40
#define DEGAT_DEMON        10
#define DEGAT_BOSS         25
#define DEGAT_EXPLOSION    15
#define CHANCE_CORRUPTION  25     /* % : un demon mort laisse une corruption */
#define RAYON_TIR_MARINE   2      /* rayon du tir auto des marines (jeu de la vie) */
#define GEN_MAX            1000   /* generations max du jeu de la vie */

int grille[MAX][MAX], suivante[MAX][MAX];
int largeur, hauteur;

long score = 0;
int kills = 0;

int jx, jy, hp, vivant;               /* le marine (joueur) */
int bossX, bossY, bossHp, bossActif;  /* le boss de fin de niveau */
static int niveauTermine = 0;

typedef struct { int x, y, dx, dy, actif; } Balle;
Balle balles[MAX_BALLES];

static volatile int musiqueDoom = 0;  /* les monstres generent la musique de DOOM */

/* ------------------------------------------------------------------ */
/* Musique de DOOM : riff d'At Doom's Gate (E1M1) en beeps             */
/* ------------------------------------------------------------------ */
static const int RIFF_DOOM[][2] = {
    { 82,110},{ 82,110},{ 82,110},{ 82,110},{  0,110},{ 82,110},{ 82,110},{ 82,110},
    {123,110},{123,110},{123,110},{123,110},{  0,110},{123,110},{130,110},{146,110},
    {165,220},{146,110},{130,110},{123,110},
    {110,220},{  0,110},{110,220},{  0,220},
    { 98,110},{ 98,110},{ 98,110},{ 98,110},{  0,110},{ 98,110},{ 98,110},{ 98,110},
    {146,110},{146,110},{165,110},{146,110},{130,110},{123,110},{110,330},{  0,220}
};
#define NB_NOTES ((int)(sizeof(RIFF_DOOM) / sizeof(RIFF_DOOM[0])))

#ifdef _WIN32
static DWORD WINAPI threadMusique(LPVOID arg) {
    (void)arg;
    while (musiqueDoom) {
        for (int i = 0; i < NB_NOTES && musiqueDoom; i++) {
            if (RIFF_DOOM[i][0] > 0) Beep((DWORD)RIFF_DOOM[i][0], (DWORD)RIFF_DOOM[i][1]);
            else Sleep((DWORD)RIFF_DOOM[i][1]);
        }
    }
    return 0;
}
#endif

/* ------------------------------------------------------------------ */
/* Entrees : fleches du clavier + clic gauche de la souris             */
/* ------------------------------------------------------------------ */
typedef struct { int type; int key; int mx, my; } Entree; /* type 1 = touche, 2 = clic gauche */

#ifdef _WIN32
static int lireEntree(Entree *e) {
    static HANDLE hIn = NULL;
    INPUT_RECORD rec;
    DWORD lus = 0;
    if (!hIn) hIn = GetStdHandle(STD_INPUT_HANDLE);
    while (PeekConsoleInput(hIn, &rec, 1, &lus) && lus > 0) {
        ReadConsoleInput(hIn, &rec, 1, &lus);
        if (rec.EventType == KEY_EVENT && rec.Event.KeyEvent.bKeyDown) {
            WORD vk = rec.Event.KeyEvent.wVirtualKeyCode;
            int ch  = rec.Event.KeyEvent.uChar.AsciiChar;
            int k = 0;
            if (vk == VK_UP     || ch == 'z' || ch == 'Z') k = 'U';
            else if (vk == VK_DOWN  || ch == 's' || ch == 'S') k = 'D';
            else if (vk == VK_LEFT  || ch == 'q' || ch == 'Q') k = 'L';
            else if (vk == VK_RIGHT || ch == 'd' || ch == 'D') k = 'R';
            else if (vk == VK_ESCAPE || ch == 'x' || ch == 'X') k = 'X';
            if (k) { e->type = 1; e->key = k; e->mx = e->my = 0; return 1; }
        } else if (rec.EventType == MOUSE_EVENT &&
                   (rec.Event.MouseEvent.dwButtonState & FROM_LEFT_1ST_BUTTON_PRESSED)) {
            e->type = 2;
            e->mx = rec.Event.MouseEvent.dwMousePosition.X;
            e->my = rec.Event.MouseEvent.dwMousePosition.Y;
            return 1;
        }
    }
    return 0;
}
#else
static struct termios oldTerm;
static int termInit = 0;
static void initTerminal(void) {
    if (!termInit) {
        tcgetattr(0, &oldTerm);
        struct termios t = oldTerm;
        t.c_lflag &= ~(ICANON | ECHO);
        tcsetattr(0, TCSANOW, &t);
        termInit = 1;
    }
}
static void restaurerTerminal(void) { if (termInit) tcsetattr(0, TCSANOW, &oldTerm); }
static int lireEntree(Entree *e) {
    fd_set f;
    FD_ZERO(&f);
    FD_SET(0, &f);
    struct timeval tv;
    tv.tv_sec = 0; tv.tv_usec = 0;
    if (select(1, &f, NULL, NULL, &tv) <= 0) return 0;
    unsigned char c;
    if (read(0, &c, 1) != 1) return 0;
    if (c == 27) {
        unsigned char a = 0, b = 0;
        if (read(0, &a, 1) == 1 && a == '[' && read(0, &b, 1) == 1) {
            e->type = 1; e->mx = e->my = 0;
            e->key = (b == 'A') ? 'U' : (b == 'B') ? 'D' : (b == 'C') ? 'R' : (b == 'D') ? 'L' : 0;
            return e->key != 0;
        }
        e->type = 1; e->key = 'X'; e->mx = e->my = 0;
        return 1;
    }
    int k = 0;
    if (c == 'z' || c == 'Z') k = 'U';
    else if (c == 's' || c == 'S') k = 'D';
    else if (c == 'q' || c == 'Q') k = 'L';
    else if (c == 'd' || c == 'D') k = 'R';
    else if (c == 'x' || c == 'X') k = 'X';
    else if (c == '\n' || c == ' ') { e->type = 2; e->mx = -1; e->my = -1; return 1; }
    if (k) { e->type = 1; e->key = k; e->mx = e->my = 0; return 1; }
    return 0;
}
#endif

static void pauseMs(int ms) {
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    usleep((useconds_t)ms * 1000);
#endif
}

/* ------------------------------------------------------------------ */
/* Utilitaires                                                         */
/* ------------------------------------------------------------------ */
static int dedans(int x, int y) { return x >= 0 && y >= 0 && x < largeur && y < hauteur; }

static int compterVivantes(void) {
    int n = 0;
    for (int y = 0; y < hauteur; y++)
        for (int x = 0; x < largeur; x++)
            if (grille[y][x] == MARINE || grille[y][x] == DEMON) n++;
    return n;
}

static int nbDemons(void) {
    int n = 0;
    for (int y = 0; y < hauteur; y++)
        for (int x = 0; x < largeur; x++)
            if (grille[y][x] == DEMON) n++;
    return n;
}

/* ------------------------------------------------------------------ */
/* Affichage : une couleur par type de cellule                         */
/* ------------------------------------------------------------------ */
static char symbole(int x, int y) {
    if (vivant && x == jx && y == jy) return '@';
    switch (grille[y][x]) {
        case MARINE:    return 'm';
        case DEMON:     return (bossActif && x == bossX && y == bossY) ? 'B' : 'd';
        case EXPLOSION: return '*';
        case OBSTACLE:  return '#';
        default:        return '.';
    }
}

static void setCouleur(char c) {
#ifdef _WIN32
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    WORD a = 0x08; /* gris fonce par defaut (cellule morte) */
    switch (c) {
        case 'm': a = FOREGROUND_GREEN; break;                              /* vert */
        case '@': a = FOREGROUND_GREEN | FOREGROUND_INTENSITY; break;       /* vert vif */
        case 'd': a = FOREGROUND_RED; break;                                /* rouge */
        case 'B': a = FOREGROUND_RED | FOREGROUND_INTENSITY; break;         /* rouge vif */
        case '*': a = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY; break; /* jaune */
        case '#': a = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE; break;      /* gris */
        default: break;
    }
    SetConsoleTextAttribute(h, a);
#else
    const char *code = "90";
    switch (c) {
        case 'm': code = "32"; break;
        case '@': code = "1;32"; break;
        case 'd': code = "31"; break;
        case 'B': code = "1;31"; break;
        case '*': code = "1;33"; break;
        case '#': code = "37"; break;
        default: break;
    }
    printf("\x1b[%sm", code);
#endif
}

static void effacerLigne(void) {
#ifdef _WIN32
    for (int i = 0; i < largeur; i++) putchar(' ');
#else
    printf("\x1b[K");
#endif
}

/* phase 1 = niveau DOOM, phase 2 = jeu de la vie */
static void afficher(long info, int phase, int tickRestant) {
    static char ecran[MAX][MAX];
#ifdef _WIN32
    COORD c = {0, 0};
    SetConsoleCursorPosition(GetStdHandle(STD_OUTPUT_HANDLE), c);
#else
    printf("\x1b[H");
#endif
    for (int y = 0; y < hauteur; y++)
        for (int x = 0; x < largeur; x++)
            ecran[y][x] = symbole(x, y);
    for (int i = 0; i < MAX_BALLES; i++)
        if (balles[i].actif && dedans(balles[i].x, balles[i].y))
            ecran[balles[i].y][balles[i].x] = '*';

    if (phase == 1)
        printf("=== DOOM : niveau%s ===", bossActif ? " - BOSS !" : "");
    else
        printf("=== JEU DE LA VIE (DOOM) ===");
    effacerLigne(); putchar('\n');

    if (phase == 1)
        printf("PV:%3d  Kills:%d  Score:%ld  Temps:%d  [fleches: bouger | clic gauche: tirer | X: quitter]",
               hp, kills, score, tickRestant);
    else
        printf("Generation:%ld  Vivantes:%d  Score:%ld  Kills:%d  [X: quitter]",
               info, compterVivantes(), score, kills);
    effacerLigne(); putchar('\n');

    for (int y = 0; y < hauteur; y++) {
        char prev = 0;
        for (int x = 0; x < largeur; x++) {
            if (ecran[y][x] != prev) { setCouleur(ecran[y][x]); prev = ecran[y][x]; }
            putchar(ecran[y][x]);
        }
#ifdef _WIN32
        setCouleur('.');
#else
        printf("\x1b[0m\x1b[K");
#endif
        putchar('\n');
    }
#ifdef _WIN32
    SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), 0x07);
#endif
}

/* ------------------------------------------------------------------ */
/* Jeu de la vie (modes "vie" et apres le niveau DOOM)                 */
/* ------------------------------------------------------------------ */

/* Choisir une forme de depart (mode jeu de la vie seul) */
static void choisirForme(void) {
    int choix, x = largeur / 2, y = hauteur / 2;

    printf("\n1. Aleatoire\n2. Planeur\n3. Clignotant\n");
    printf("4. Crapaud\n5. Bloc\n6. Ruche\nChoix : ");
    if (scanf("%d", &choix) != 1) choix = 1;

    for (int i = 0; i < hauteur; i++)
        for (int j = 0; j < largeur; j++)
            grille[i][j] = MORTE;

#define METTRE(xx, yy) do { int a_ = (xx), b_ = (yy); if (dedans(a_, b_)) grille[b_][a_] = MARINE; } while (0)
    switch (choix) {
        case 1:
            for (int i = 0; i < hauteur; i++)
                for (int j = 0; j < largeur; j++)
                    grille[i][j] = (rand() % 2) ? MARINE : MORTE;
            break;
        case 2: /* Planeur */
            METTRE(x+1, y); METTRE(x+2, y+1);
            METTRE(x, y+2); METTRE(x+1, y+2); METTRE(x+2, y+2);
            break;
        case 3: /* Clignotant */
            METTRE(x-1, y); METTRE(x, y); METTRE(x+1, y);
            break;
        case 4: /* Crapaud */
            METTRE(x, y); METTRE(x+1, y); METTRE(x+2, y);
            METTRE(x-1, y+1); METTRE(x, y+1); METTRE(x+1, y+1);
            break;
        case 5: /* Bloc */
            METTRE(x, y); METTRE(x+1, y); METTRE(x, y+1); METTRE(x+1, y+1);
            break;
        case 6: /* Ruche */
            METTRE(x, y); METTRE(x+1, y);
            METTRE(x-1, y+1); METTRE(x+2, y+1);
            METTRE(x, y+2); METTRE(x+1, y+2);
            break;
        default:
            printf("Choix invalide !\n");
            break;
    }
#undef METTRE
}

/* Compte les voisins vivants (et parmi eux les demons), grille torique */
static void compterVoisins(int x, int y, int *viv, int *dem) {
    *viv = 0; *dem = 0;
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
            if (dx == 0 && dy == 0) continue;
            int c = grille[(y + dy + hauteur) % hauteur][(x + dx + largeur) % largeur];
            if (c == MARINE || c == DEMON) { (*viv)++; if (c == DEMON) (*dem)++; }
        }
}

/* Generation suivante : regles de Conway + regles speciales DOOM */
static void evolution(void) {
    for (int y = 0; y < hauteur; y++)
        for (int x = 0; x < largeur; x++)
            suivante[y][x] = MORTE;

    /* 1) Les marines tirent automatiquement sur les demons proches.
          Un demon tue devient une explosion, ou une zone de corruption. */
    for (int y = 0; y < hauteur; y++)
        for (int x = 0; x < largeur; x++)
            if (grille[y][x] == MARINE)
                for (int dy = -RAYON_TIR_MARINE; dy <= RAYON_TIR_MARINE; dy++)
                    for (int dx = -RAYON_TIR_MARINE; dx <= RAYON_TIR_MARINE; dx++) {
                        if (dx == 0 && dy == 0) continue;
                        int nx = (x + dx + largeur) % largeur;
                        int ny = (y + dy + hauteur) % hauteur;
                        if (grille[ny][nx] == DEMON)
                            suivante[ny][nx] = (rand() % 100 < CHANCE_CORRUPTION) ? OBSTACLE : EXPLOSION;
                    }

    /* 2) Regles de Conway etendues */
    for (int y = 0; y < hauteur; y++)
        for (int x = 0; x < largeur; x++) {
            int c = grille[y][x];
            if (c == OBSTACLE) { suivante[y][x] = OBSTACLE; continue; } /* infranchissable */
            if (c == DEMON && (suivante[y][x] == EXPLOSION || suivante[y][x] == OBSTACLE))
                continue; /* demon tue par un marine ce tour-ci */
            if (c == EXPLOSION) { suivante[y][x] = MORTE; continue; } /* l'explosion se consume */
            int viv, dem;
            compterVoisins(x, y, &viv, &dem);
            if (c == MARINE || c == DEMON)
                suivante[y][x] = (viv == 2 || viv == 3) ? c : MORTE;
            else if (viv == 3)
                /* naissance : les demons se reproduisent lorsqu'ils ont
                   suffisamment de voisins demons */
                suivante[y][x] = (dem >= 2) ? DEMON : MARINE;
        }

    /* 3) Les explosions detruisent les cellules autour d'elles */
    for (int y = 0; y < hauteur; y++)
        for (int x = 0; x < largeur; x++)
            if (grille[y][x] == EXPLOSION)
                for (int dy = -1; dy <= 1; dy++)
                    for (int dx = -1; dx <= 1; dx++) {
                        if (dx == 0 && dy == 0) continue;
                        int nx = (x + dx + largeur) % largeur;
                        int ny = (y + dy + hauteur) % hauteur;
                        if (suivante[ny][nx] != OBSTACLE)
                            suivante[ny][nx] = MORTE;
                    }

    for (int y = 0; y < hauteur; y++)
        for (int x = 0; x < largeur; x++)
            grille[y][x] = suivante[y][x];
}

static void boucleJeuDeLaVie(long genMax) {
    long gen = 0;
    while (gen < genMax) {
        afficher(gen, 2, 0);
        Entree e;
        while (lireEntree(&e))
            if (e.type == 1 && e.key == 'X') { gen = genMax; break; }
        if (gen >= genMax) break;
        evolution();
        gen++;
        score += compterVivantes(); /* chaque generation augmente le score */
        if (compterVivantes() == 0) break;
        pauseMs(120);
    }
    printf("\n=== FIN DU JEU DE LA VIE ===\nGenerations : %ld\nScore final : %ld\nKills : %d\n",
           gen, score, kills);
}

/* ------------------------------------------------------------------ */
/* Niveau DOOM (shooter)                                               */
/* ------------------------------------------------------------------ */
static void initNiveau(void) {
    for (int y = 0; y < hauteur; y++)
        for (int x = 0; x < largeur; x++)
            grille[y][x] = (rand() % 100 < 3) ? OBSTACLE : MORTE; /* quelques obstacles */
    jx = largeur / 2; jy = hauteur / 2;
    grille[jy][jx] = MARINE;
    hp = HP_JOUEUR;
    vivant = 1;
    kills = 0;
    score = 0;
    bossActif = 0; bossHp = 0;
    niveauTermine = 0;
    for (int i = 0; i < MAX_BALLES; i++) balles[i].actif = 0;
    musiqueDoom = 0;
}

static void spawnDemon(void) {
    if (nbDemons() >= MAX_DEMONS) return;
    for (int t = 0; t < 30; t++) {
        int x = rand() % largeur, y = rand() % hauteur;
        if (grille[y][x] == MORTE) {
            grille[y][x] = DEMON;
            musiqueDoom = 1; /* les monstres generent la musique de DOOM */
            return;
        }
    }
}

static void spawnBoss(void) {
    int bx = -1, by = -1;
    for (int t = 0; t < 60 && bx < 0; t++) {
        int x = rand() % largeur, y = rand() % hauteur;
        if (grille[y][x] == MORTE && abs(x - jx) + abs(y - jy) > largeur / 4) { bx = x; by = y; }
    }
    if (bx < 0)
        for (int y = 0; y < hauteur && bx < 0; y++)
            for (int x = 0; x < largeur && bx < 0; x++)
                if (grille[y][x] == MORTE) { bx = x; by = y; }
    if (bx < 0) return;
    grille[by][bx] = DEMON;
    bossX = bx; bossY = by; bossHp = BOSS_HP; bossActif = 1;
    musiqueDoom = 1;
}

/* Un demon meurt : explosion, ou zone de corruption (obstacle) */
static void tuerDemon(int x, int y) {
    kills++;
    score += 100;
    grille[y][x] = (rand() % 100 < CHANCE_CORRUPTION) ? OBSTACLE : EXPLOSION;
}

/* Les explosions detruisent les cellules autour d'elles */
static void resoudreExplosions(void) {
    for (int y = 0; y < hauteur; y++)
        for (int x = 0; x < largeur; x++)
            if (grille[y][x] == EXPLOSION) {
                for (int dy = -1; dy <= 1; dy++)
                    for (int dx = -1; dx <= 1; dx++) {
                        if (dx == 0 && dy == 0) continue;
                        int nx = x + dx, ny = y + dy;
                        if (!dedans(nx, ny)) continue;
                        int c = grille[ny][nx];
                        if (c == OBSTACLE || c == EXPLOSION) continue;
                        if (nx == jx && ny == jy) { hp -= DEGAT_EXPLOSION; continue; }
                        if (c == DEMON) {
                            if (bossActif && nx == bossX && ny == bossY) {
                                bossHp -= 5;
                                if (bossHp <= 0) {
                                    bossActif = 0; kills++; score += 1000; niveauTermine = 1;
                                    grille[ny][nx] = EXPLOSION;
                                }
                            } else {
                                kills++;
                                grille[ny][nx] = (rand() % 100 < CHANCE_CORRUPTION) ? OBSTACLE : MORTE;
                            }
                        } else grille[ny][nx] = MORTE;
                    }
                grille[y][x] = MORTE;
            }
}

/* Tir (clic gauche) : un projectile jaune part vers la cible */
static void tirer(int tx, int ty) {
    int dx = (tx > jx) - (tx < jx);
    int dy = (ty > jy) - (ty < jy);
    if (dx == 0 && dy == 0) return;
    for (int i = 0; i < MAX_BALLES; i++)
        if (!balles[i].actif) {
            balles[i].x = jx + dx; balles[i].y = jy + dy;
            balles[i].dx = dx; balles[i].dy = dy;
            balles[i].actif = 1;
            return;
        }
}

/* Le marine tire automatiquement sur le demon le plus proche */
static void autoTirer(void) {
    int bx = -1, by = -1, best = PORTEE_MARINE + 1;
    for (int y = 0; y < hauteur; y++)
        for (int x = 0; x < largeur; x++)
            if (grille[y][x] == DEMON) {
                int dx = abs(x - jx), dy = abs(y - jy);
                int d = (dx > dy) ? dx : dy; /* distance de Chebyshev */
                if (d > 0 && d < best) { best = d; bx = x; by = y; }
            }
    if (bx >= 0) tirer(bx, by);
}

static void majBalles(void) {
    for (int i = 0; i < MAX_BALLES; i++) {
        if (!balles[i].actif) continue;
        int nx = balles[i].x + balles[i].dx;
        int ny = balles[i].y + balles[i].dy;
        if (!dedans(nx, ny)) { balles[i].actif = 0; continue; }
        int c = grille[ny][nx];
        if (c == OBSTACLE) {
            grille[ny][nx] = EXPLOSION; /* le projectile explose contre un obstacle */
            balles[i].actif = 0;
            continue;
        }
        if (c == DEMON) {
            if (bossActif && nx == bossX && ny == bossY) {
                bossHp--;
                if (bossHp <= 0) {
                    grille[ny][nx] = EXPLOSION;
                    bossActif = 0; kills++; score += 1000; niveauTermine = 1;
                }
            } else tuerDemon(nx, ny);
            balles[i].actif = 0;
            continue;
        }
        if (c == EXPLOSION) { balles[i].actif = 0; continue; }
        balles[i].x = nx; balles[i].y = ny;
    }
}

/* Les demons foncent sur le joueur */
static void majDemons(void) {
    int xs[MAX_DEMONS + 1], ys[MAX_DEMONS + 1], n = 0;
    for (int y = 0; y < hauteur && n <= MAX_DEMONS; y++)
        for (int x = 0; x < largeur && n <= MAX_DEMONS; x++)
            if (grille[y][x] == DEMON) { xs[n] = x; ys[n] = y; n++; }
    for (int i = 0; i < n; i++) {
        int x = xs[i], y = ys[i];
        if (grille[y][x] != DEMON) continue; /* deja mort ce tick */
        int estBoss = (bossActif && x == bossX && y == bossY);
        if (abs(jx - x) <= 1 && abs(jy - y) <= 1) {
            /* attaque de contact : le demon explose sur le joueur */
            if (estBoss) {
                hp -= DEGAT_BOSS;
                grille[y][x] = EXPLOSION;
                bossActif = 0; kills++; score += 1000; niveauTermine = 1;
            } else {
                hp -= DEGAT_DEMON;
                grille[y][x] = EXPLOSION;
            }
            continue;
        }
        int dx = (jx > x) - (jx < x);
        int dy = (jy > y) - (jy < y);
        int opts[3][2] = { {dx, dy}, {dx, 0}, {0, dy} };
        for (int o = 0; o < 3; o++) {
            int nx = x + opts[o][0], ny = y + opts[o][1];
            if (dedans(nx, ny) && grille[ny][nx] == MORTE) {
                grille[y][x] = MORTE;
                grille[ny][nx] = DEMON;
                if (estBoss) { bossX = nx; bossY = ny; }
                break;
            }
        }
    }
}

/* A la mort du joueur ou a la fin du niveau, le jeu de la vie se lance.
   Plus le nombre de monstres tues est grand, plus il y a de cellules
   vivantes de base. */
static void lancerJeuDeLaVie(void) {
    int densite = 5 + kills * 2; /* pourcentage de cellules vivantes de base */
    if (densite > 45) densite = 45;
    for (int y = 0; y < hauteur; y++)
        for (int x = 0; x < largeur; x++) {
            int c = grille[y][x];
            if (c == OBSTACLE) suivante[y][x] = OBSTACLE;          /* obstacles conserves */
            else if (c == DEMON) suivante[y][x] = DEMON;           /* demons survivants */
            else if (vivant && x == jx && y == jy) suivante[y][x] = MARINE; /* le marine */
            else if (rand() % 100 < densite) suivante[y][x] = (rand() % 2) ? DEMON : MARINE;
            else suivante[y][x] = MORTE;
        }
    for (int y = 0; y < hauteur; y++)
        for (int x = 0; x < largeur; x++)
            grille[y][x] = suivante[y][x];
    musiqueDoom = 0;
    score += kills * 100;
}

static void boucleDoom(void) {
    initNiveau();
    long tick = 0;
    int autoTir = 0;
    while (vivant && !niveauTermine) {
        Entree e;
        while (lireEntree(&e)) {
            if (e.type == 1) {
                if (e.key == 'X') { vivant = 0; break; }
                int nx = jx, ny = jy;
                if (e.key == 'U') ny--;
                else if (e.key == 'D') ny++;
                else if (e.key == 'L') nx--;
                else if (e.key == 'R') nx++;
                if (dedans(nx, ny) && grille[ny][nx] != OBSTACLE &&
                    grille[ny][nx] != DEMON && grille[ny][nx] != EXPLOSION) {
                    grille[jy][jx] = MORTE;
                    jx = nx; jy = ny;
                    grille[jy][jx] = MARINE;
                }
            } else if (e.type == 2) {
                /* clic gauche : tir vers la cellule cliquee
                   (2 lignes d'en-tete au-dessus de la grille) */
                int tx = e.mx, ty = e.my - 2;
                if (tx < 0) {
                    /* variante clavier : tir automatique vers le demon le plus proche */
                    int bx = -1, by = -1, best = 1 << 30;
                    for (int y = 0; y < hauteur; y++)
                        for (int x = 0; x < largeur; x++)
                            if (grille[y][x] == DEMON) {
                                int d = abs(x - jx) + abs(y - jy);
                                if (d < best) { best = d; bx = x; by = y; }
                            }
                    if (bx >= 0) { tx = bx; ty = by; }
                }
                if (dedans(tx, ty)) tirer(tx, ty);
            }
        }
        if (!vivant) break;

        if (tick % SPAWN_DEMON == 0) spawnDemon();
        if (tick >= DUREE_NIVEAU && !bossActif) spawnBoss(); /* boss de fin de niveau */
        if (++autoTir >= AUTO_TIR) { autoTir = 0; autoTirer(); }

        majBalles();
        resoudreExplosions();
        if (tick % 2 == 0) majDemons();
        if (hp <= 0) vivant = 0;

        afficher(tick, 1, (int)(DUREE_NIVEAU - tick));
        tick++;
        pauseMs(TICK_MS);
    }

    musiqueDoom = 0;
    printf("\n%s\nLancement du JEU DE LA VIE...\n",
           niveauTermine ? "NIVEAU TERMINE !" : "VOUS ETES MORT...");
    pauseMs(800);
    lancerJeuDeLaVie();
    boucleJeuDeLaVie(GEN_MAX);
}

/* ------------------------------------------------------------------ */
/* Programme principal                                                 */
/* ------------------------------------------------------------------ */
int main(int argc, char **argv) {
    srand((unsigned)time(NULL));

    printf("Largeur (5 a %d) : ", MAX);
    scanf("%d", &largeur);
    printf("Hauteur (5 a %d) : ", MAX);
    scanf("%d", &hauteur);

    if (largeur < 5 || largeur > MAX || hauteur < 5 || hauteur > MAX) {
        printf("Taille invalide !\n");
        return 1;
    }

#ifdef _WIN32
    HANDLE hIn = GetStdHandle(STD_INPUT_HANDLE);
    DWORD consoleMode = 0;
    if (GetConsoleMode(hIn, &consoleMode))
        SetConsoleMode(hIn, (consoleMode & ~ENABLE_QUICK_EDIT_MODE) | ENABLE_MOUSE_INPUT | ENABLE_WINDOW_INPUT);
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    if (GetConsoleScreenBufferInfo(hOut, &csbi)) {
        COORD t;
        t.X = (SHORT)((largeur + 4 > csbi.dwSize.X) ? largeur + 4 : csbi.dwSize.X);
        t.Y = (SHORT)((hauteur + 6 > csbi.dwSize.Y) ? hauteur + 6 : csbi.dwSize.Y);
        SetConsoleScreenBufferSize(hOut, t);
        SMALL_RECT r;
        r.Left = 0; r.Top = 0;
        r.Right = (SHORT)(t.X - 1);
        r.Bottom = (SHORT)((hauteur + 5 < t.Y - 1) ? hauteur + 5 : t.Y - 1);
        SetConsoleWindowInfo(hOut, TRUE, &r);
    }
    system("cls");
    CreateThread(NULL, 0, threadMusique, NULL, 0, NULL);
#else
    printf("\x1b[2J");
    initTerminal();
#endif

    int mode = 1;
    if (argc > 1 && strcmp(argv[1], "vie") == 0)
        mode = 2;
    else {
        printf("\n1. DOOM : niveau shooter, puis le jeu de la vie se lance\n");
        printf("2. Jeu de la vie seul\nChoix : ");
        if (scanf("%d", &mode) != 1) mode = 1;
    }

    if (mode == 2) {
        choisirForme();
        boucleJeuDeLaVie(GEN_MAX);
    } else {
        boucleDoom();
    }

    musiqueDoom = 0;
#ifndef _WIN32
    restaurerTerminal();
#endif
    return 0;
}
