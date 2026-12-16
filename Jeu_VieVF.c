/* Symphonie de la Vie - jeu de la vie multijoueur (C99 + raylib >= 5.0) */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "raylib.h"

#define NMAX 150
#define JMAX 4
#define NEUTRE 5          /* propriétaire des gliders d'explosion */
#define INERTE 6          /* cellules d'un joueur éliminé */
#define MAXEL 6           /* structures par joueur */
#define MAXN 12           /* notes mémorisées (mélodie la plus longue) */
#define SW 36             /* largeur maximale d'une structure */
#define SH 36             /* hauteur maximale */
#define BOSS 7            /* propriétaire des cellules du boss */
#define PV_BOSS 260       /* points de vie du boss par joueur */
#define DNOTE 0.19f       /* durée d'une note du boss (s) */
#define NOTES_BOSS 768    /* longueur de la musique = temps imparti */
#define ZB 4              /* demi-côté du corps du boss (9 x 9) */
#define TOUCHES 10        /* touches par rangée */
#define NBM 7             /* nombre de mélodies */
#define APPARITION 20     /* générations bloquées avant un nouveau paquet */
#define DIST 10           /* cases vides minimum entre deux formes */
#define PORTEE_COEUR 3
#define RAYON_BOOM 4
#define TEMPS 15.0
#define GEN_MAX 3000
#define VUE 680           /* taille de la carte à l'écran */

typedef enum { MENU, AIDE, PRET, CREATION, PLACEMENT, COEUR, JEU, FIN } Etat;
typedef struct { int x, y; bool vivant; } Coeur;
typedef struct { int x, y; float t; } Boom;

static unsigned char g[NMAX][NMAX], suiv[NMAX][NMAX];
static bool forme[JMAX][SH][SW];
static Coeur coeur[JMAX], centre[JMAX];
static Boom booms[32];
static int nj = 2, N = 60, joueur, cx, cy, gen, gagnant, iboom;
static Sound notes[TOUCHES], notesBoss[13], sonBoom, sonVitre;
static bool secret, boss;
static float rouge, flash, tBoss;
static int bossPV, bossPVmax, noteBoss, bossx, bossy;

/* ---------- Mélodies -> structures (0=Do 1=Ré ... 6=Si) ---------- */
typedef struct { const char *air, *partition, *nom, *motif; int n, notes[MAXN], ns, suite[8]; } Melodie;
static const Melodie MEL[NBM] = {
    { "Frère Jacques", "Do Ré Mi Do", "Planeur", ".O./..O/OOO", 4, {0,1,2,0}, 7, {0,1,2,0,2,3,4} },
    { "Au clair de la lune", "Do Do Do Ré Mi", "Vaisseau", ".O..O/O..../O...O/OOOO.", 5, {0,0,0,1,2}, 8, {1,1,1,0,2,1,1,0} },
    { "Ode à la joie", "Mi Mi Fa Sol", "R-pentomino", ".OO/OO./.O.", 4, {2,2,3,4}, 8, {4,3,2,1,0,0,1,2} },
    { "Ah ! vous dirai-je", "Do Do Sol Sol La La Sol", "Gland", ".O...../...O.../OO..OOO", 7, {0,0,4,4,5,5,4}, 7, {3,3,2,2,1,1,0} },
    { "Arpège", "Do Mi Sol Do", "Pulsar",
      "..OOO...OOO../............./O....O.O....O/O....O.O....O/O....O.O....O/..OOO...OOO../"
      "............./..OOO...OOO../O....O.O....O/O....O.O....O/O....O.O....O/............./..OOO...OOO..",
      4, {0,2,4,0}, 3, {4,2,0} },
    { "Gamme descendante", "Sol Fa Mi Ré Do", "Pi", "OOO/O.O/O.O", 5, {4,3,2,1,0}, 3, {6,5,4} },
    /* longue mélodie : grosse structure (aucune fenêtre ne doit égaler une mélodie courte) */
    { "Longue mélodie", "La La Si Si Fa Fa Ré Ré La Sol Mi Do", "Canon de Gosper",
      "........................O.........../......................O.O.........../............OO......OO............OO/...........O...O....OO............OO/OO........O.....O...OO............../OO........O...O.OO....O.O.........../..........O.....O.......O.........../...........O...O..................../............OO......................",
      12, {5,5,6,6,3,3,1,1,5,4,2,0}, 0, {0} } };
static int joue[MAXN], njoue, choisie;
static int elems[JMAX][MAXEL], nel[JMAX], idx;   /* structures gagnées / à placer */

/* pièces évoluées : EVO[m] est la suite de MEL[m] (identifiant de pièce = NBM + m) */
typedef struct { const char *nom, *motif; } Evol;
static const Evol EVO[NBM] = {
    { "Vaisseau moyen", "...O../.O...O/O...../O....O/OOOOO." },
    { "Vaisseau lourd", "...OO../.O....O/O....../O.....O/OOOOOO." },
    { "Lapins", "O...OOO/OOO..O./.O....." },
    { "Gland jumeau", ".O...../...O.../OO..OOO/......./.O...../...O.../OO..OOO" },
    { "Galaxie de Kok", "OOOOOO.OO/OOOOOO.OO/.......OO/OO.....OO/OO.....OO/OO.....OO/OO......./OO.OOOOOO/OO.OOOOOO" },
    { "Pentadécathlon", "..O....O../OO.OOOO.OO/..O....O.." },
    { "", "" } };
static int attente = -1, isuite;   /* mélodie dont on attend la suite */

static const char *motifPiece(int e) { return e < NBM ? MEL[e].motif : EVO[e - NBM].motif; }
static const char *nomPiece(int e) { return e < NBM ? MEL[e].nom : EVO[e - NBM].nom; }

static void charger(int e) {
    const char *mo = motifPiece(e);
    int w = (int)strcspn(mo, "/"), h = ((int)strlen(mo) + 1) / (w + 1);
    memset(forme[joueur], 0, sizeof forme[joueur]);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++)
        forme[joueur][y + (SH - h) / 2][x + (SW - w) / 2] = mo[y * (w + 1) + x] == 'O';
    choisie = e;
}

/* rotation de 90° dans le sens horaire, répétée "quarts" fois ; la forme reste centrée */
static void tourner(int quarts) {
    static bool tmp[SH][SW];
    while (quarts--) {
        int x0 = SW, x1 = -1, y0 = SH, y1 = -1;
        for (int y = 0; y < SH; y++) for (int x = 0; x < SW; x++) if (forme[joueur][y][x]) {
            if (x < x0) x0 = x;
            if (x > x1) x1 = x;
            if (y < y0) y0 = y;
            if (y > y1) y1 = y;
        }
        if (x1 < 0) return;
        int w = x1 - x0 + 1, h = y1 - y0 + 1;
        memset(tmp, 0, sizeof tmp);
        for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++)
            if (forme[joueur][y][x])
                tmp[(SH - w) / 2 + (x - x0)][(SW - h) / 2 + (h - 1 - (y - y0))] = true;
        memcpy(forme[joueur], tmp, sizeof tmp);
    }
}

static void ecouter(int note) {
    if (attente >= 0) {   /* on attend la suite de l'air */
        if (note == MEL[attente].suite[isuite]) {
            if (++isuite == MEL[attente].ns) {   /* air terminé : la pièce évolue */
                elems[joueur][nel[joueur] - 1] = NBM + attente;
                charger(NBM + attente);
                attente = -1;
                njoue = 0;
            }
            return;
        }
        attente = -1;   /* fausse note : l'évolution est perdue */
        njoue = 0;
    }
    if (njoue == MAXN) { memmove(joue, joue + 1, (MAXN - 1) * sizeof *joue); njoue = MAXN - 1; }
    joue[njoue++] = note;
    for (int m = 0; m < NBM; m++)
        if (njoue >= MEL[m].n &&
            !memcmp(joue + njoue - MEL[m].n, MEL[m].notes, MEL[m].n * sizeof *joue)) {
            if (nel[joueur] < MAXEL) {
                charger(m);
                elems[joueur][nel[joueur]++] = m;
                if (MEL[m].ns) { attente = m; isuite = 0; }
            }
            njoue = 0;
            return;
        }
}
static const Color COUL[8] = { BLANK, {80,170,255,255}, {255,90,90,255},
    {90,220,120,255}, {250,200,60,255}, {220,220,220,255}, {75,75,85,255}, {170,60,230,255} };

static int tore(int a) { return ((a % N) + N) % N; }
static int ecart(int a, int b) { int d = abs(a - b); return d < N - d ? d : N - d; }
static int tailleMin(void) { return secret ? 60 + 10 * nj : 40 + 20 * nj; }
static bool appui(int k) { return IsKeyPressed(k) || IsKeyPressedRepeat(k); }

static Sound synthese(float f, float duree, int type) {
    int n = (int)(22050 * duree);
    short *d = malloc(n * sizeof *d);
    for (int i = 0; i < n; i++) {
        float sn = sinf(2 * PI * f * i / 22050);
        float v = type == 1 ? GetRandomValue(-1000, 1000) / 1000.0f
                : type == 2 ? (sn > 0 ? 0.5f : -0.5f) + 0.5f * sn : sn;
        d[i] = (short)(v * (1.0f - (float)i / n) * 9000);
    }
    Wave w = { (unsigned)n, 22050, 16, 1, d };
    Sound s = LoadSoundFromWave(w);
    free(d);
    return s;
}

/* éclat de verre (bruit bref) + chute de fréquence + grondement grave */
static Sound synthVitre(void) {
    int n = (int)(22050 * 1.6f);
    short *d = malloc(n * sizeof *d);
    float phase = 0;
    for (int i = 0; i < n; i++) {
        float t = i / 22050.0f;
        phase += 2 * PI * (40.0f + 200.0f * expf(-t * 2.5f)) / 22050;
        float v = 0.5f * sinf(phase) * expf(-t * 1.2f)
                + 0.7f * (GetRandomValue(-1000, 1000) / 1000.0f) * expf(-t * 10.0f)
                + 0.3f * sinf(2 * PI * 50 * t) * expf(-t * 1.5f);
        v = v > 1 ? 1 : v < -1 ? -1 : v;
        d[i] = (short)(v * 14000);
    }
    Wave w = { (unsigned)n, 22050, 16, 1, d };
    Sound snd = LoadSoundFromWave(w);
    free(d);
    return snd;
}

/* ---------- Placement ---------- */
static bool formeValide(void) {
    for (int y = 0; y < SH; y++) for (int x = 0; x < SW; x++) {
        if (!forme[joueur][y][x]) continue;
        int mx = tore(cx + x - SW/2), my = tore(cy + y - SH/2);
        if (boss && ecart(mx, bossx) <= ZB + DIST && ecart(my, bossy) <= ZB + DIST) return false;
        for (int dy = -DIST; dy <= DIST; dy++) for (int dx = -DIST; dx <= DIST; dx++) {
            int o = g[tore(my + dy)][tore(mx + dx)];
            bool allie = boss && o >= 1 && o <= JMAX;   /* coopération : seul le contact est interdit */
            if (o && ((o != joueur + 1 && !allie) || (abs(dx) <= 1 && abs(dy) <= 1))) return false;
        }
    }
    return true;
}

static bool coeurValide(void) {
    if (g[cy][cx]) return false;
    for (int dy = -PORTEE_COEUR; dy <= PORTEE_COEUR; dy++)
        for (int dx = -PORTEE_COEUR; dx <= PORTEE_COEUR; dx++)
            if (g[tore(cy + dy)][tore(cx + dx)] == joueur + 1) return true;
    return false;
}

/* ---------- Simulation ---------- */
static void exploser(int x, int y) {
    static const int pos[8][2] = { {-8,-8},{0,-9},{8,-8},{9,0},{8,8},{0,9},{-8,8},{-9,0} };
    static const int glider[5][2] = { {1,0},{2,1},{0,2},{1,2},{2,2} };

    for (int dy = -RAYON_BOOM; dy <= RAYON_BOOM; dy++)
        for (int dx = -RAYON_BOOM; dx <= RAYON_BOOM; dx++)
            g[tore(y + dy)][tore(x + dx)] = 0;
    for (int p = 0; p < nj; p++)
        if (ecart(x, coeur[p].x) <= RAYON_BOOM && ecart(y, coeur[p].y) <= RAYON_BOOM)
            coeur[p].vivant = false;

    int ordre[8] = { 0,1,2,3,4,5,6,7 };
    for (int i = 7; i > 0; i--) {
        int j = GetRandomValue(0, i), t = ordre[i];
        ordre[i] = ordre[j]; ordre[j] = t;
    }
    int nb = GetRandomValue(4, 8);
    for (int i = 0; i < nb; i++) {
        int ox = pos[ordre[i]][0], oy = pos[ordre[i]][1];
        /* le glider s'éloigne du centre ; sens tiré au sort sur les axes */
        int sx = ox ? (ox > 0 ? 1 : -1) : (GetRandomValue(0, 1) ? 1 : -1);
        int sy = oy ? (oy > 0 ? 1 : -1) : (GetRandomValue(0, 1) ? 1 : -1);
        for (int c = 0; c < 5; c++)
            g[tore(y + oy + sy * (glider[c][1] - 1))]
             [tore(x + ox + sx * (glider[c][0] - 1))] = NEUTRE;
    }
    booms[iboom] = (Boom){ x, y, 1.0f };
    iboom = (iboom + 1) % 32;
    PlaySound(sonBoom);
}

static int equipe(int o) { return boss && o >= 1 && o <= JMAX ? 1 : o; }

static void generation(void) {
    static int chocs[NMAX * NMAX][2];
    int nc = 0;
    for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
        int cnt[8] = { 0 }, ec[8] = { 0 }, n = 0, camps = 0, chef = NEUTRE, moi = g[y][x];
        for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
            if (!dx && !dy) continue;
            int o = g[tore(y + dy)][tore(x + dx)];
            if (o && o != INERTE) { n++; cnt[o]++; ec[equipe(o)]++; }
        }
        static const int camp[5] = { 1, 2, 3, 4, BOSS };
        for (int i = 0; i < 5; i++) {
            int p = camp[i];
            if (ec[p]) camps++;
            if (cnt[p] && (chef == NEUTRE || cnt[p] > cnt[chef])) chef = p;
        }
        bool choc;
        if (moi == INERTE) {   /* figée : ne vit, ne meurt, ne heurte plus */
            suiv[y][x] = INERTE;
            choc = false;
        } else if (moi) {
            suiv[y][x] = (n == 2 || n == 3) ? moi : 0;
            choc = moi != NEUTRE && camps - (ec[equipe(moi)] > 0) > 0;
        } else {
            suiv[y][x] = (n == 3) ? chef : 0;
            choc = n == 3 && camps >= 2;
        }
        if (choc) { chocs[nc][0] = x; chocs[nc][1] = y; nc++; }
    }
    memcpy(g, suiv, sizeof g);

    int faits[64][2], nf = 0;
    for (int i = 0; i < nc && nf < 64; i++) {
        bool proche = false;
        for (int j = 0; j < nf; j++)
            if (ecart(chocs[i][0], faits[j][0]) < 12 && ecart(chocs[i][1], faits[j][1]) < 12)
                proche = true;
        if (proche) continue;
        faits[nf][0] = chocs[i][0]; faits[nf][1] = chocs[i][1]; nf++;
        exploser(chocs[i][0], chocs[i][1]);
    }
    gen++;

    /* un coeur meurt si une cellule adverse ou neutre l'occupe */
    int restants = 0;
    for (int p = 0; p < nj; p++) {
        int o = g[coeur[p].y][coeur[p].x];
        if (o && o != INERTE && o != p + 1 && !(boss && o <= JMAX)) coeur[p].vivant = false;   /* coop : les alliés ne tuent pas */
        if (coeur[p].vivant) restants++;
    }
    for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
        int o = g[y][x];
        if (o >= 1 && o <= nj && !coeur[o - 1].vivant) g[y][x] = INERTE;
    }
    gagnant = -1;
    if (restants == 1)
        for (int p = 0; p < nj; p++) if (coeur[p].vivant) gagnant = p;
}

/* ---------- Anti-blocage, joueur par joueur ---------- */
static unsigned hist[JMAX][32];
static int fige[JMAX];   /* générations consécutives sans progression */

static bool paquet(int p) {
    static const int r[5][2] = { {1,0},{2,0},{0,1},{1,1},{1,2} };  /* R-pentomino */
    int k = 0, bx = coeur[p].x, by = coeur[p].y;
    for (int y = 0; y < N; y++) for (int x = 0; x < N; x++)
        if (g[y][x] == p + 1 && GetRandomValue(0, k++) == 0) { bx = x; by = y; }

    for (int essai = 0; essai < 100; essai++) {
        int portee = 5 + essai / 5;
        int x = tore(bx + GetRandomValue(-portee, portee));
        int y = tore(by + GetRandomValue(-portee, portee));
        bool libre = true;
        for (int q = 0; q < nj; q++)   /* loin des coeurs */
            if (coeur[q].vivant && ecart(x, coeur[q].x) < 6 && ecart(y, coeur[q].y) < 6) libre = false;
        for (int dy = -5; dy <= 7; dy++) for (int dx = -5; dx <= 7; dx++) {
            int o = g[tore(y + dy)][tore(x + dx)];   /* loin des adversaires */
            if (o && o != NEUTRE && o != p + 1 && !(boss && o <= JMAX)) libre = false;
        }
        if (!libre) continue;
        for (int c = 0; c < 5; c++) g[tore(y + r[c][1])][tore(x + r[c][0])] = p + 1;
        return true;
    }
    return false;
}

static void relancer(void) {
    for (int p = 0; p < nj; p++) {
        if (!coeur[p].vivant) continue;
        unsigned h = 2166136261u;
        for (int y = 0; y < N; y++) for (int x = 0; x < N; x++)
            h = (h ^ (g[y][x] == p + 1)) * 16777619u;
        bool repete = false;   /* figé, oscillant ou éteint */
        for (int i = 0; i < 32; i++) if (hist[p][i] == h) repete = true;
        hist[p][gen % 32] = h;
        fige[p] = repete ? fige[p] + 1 : 0;
        if (fige[p] >= APPARITION && paquet(p)) fige[p] = 0;
    }
}

static bool terminee(void) {
    int restants = 0;
    for (int p = 0; p < nj; p++) restants += coeur[p].vivant;
    if (boss) return bossPV <= 0 || restants == 0 || noteBoss >= NOTES_BOSS;
    return restants <= 1 || gen >= GEN_MAX;
}

/* ---------- Boss ---------- */
/* pose un motif (rotation 0..3) dans la grille */
static void poser(const char *mo, int x, int y, int rot, int own) {
    int w = (int)strcspn(mo, "/"), h = ((int)strlen(mo) + 1) / (w + 1);
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
        if (mo[j * (w + 1) + i] != 'O') continue;
        int u = i, v = j;
        if (rot == 1) { u = h - 1 - j; v = i; }
        else if (rot == 2) { u = w - 1 - i; v = h - 1 - j; }
        else if (rot == 3) { u = j; v = w - 1 - i; }
        g[tore(y + v)][tore(x + u)] = own;
    }
}

/* toutes les 6 notes du boss : une forme aléatoire apparaît (pièces évoluées en 2e moitié) */
static void invoquer(void) {
    int e = GetRandomValue(0, NBM - 2);
    if (tBoss > NOTES_BOSS * DNOTE / 2 && GetRandomValue(0, 1)) e += NBM;
    for (int essai = 0; essai < 40; essai++) {
        int x = GetRandomValue(0, N - 1), y = GetRandomValue(0, N - 1);
        bool ok = ecart(x, bossx) > ZB + 9 || ecart(y, bossy) > ZB + 9;
        for (int p = 0; p < nj; p++)   /* jamais collé à un coeur */
            if (coeur[p].vivant && ecart(x, coeur[p].x) < 14 && ecart(y, coeur[p].y) < 14) ok = false;
        if (!ok) continue;
        poser(motifPiece(e), x, y, GetRandomValue(0, 3), BOSS);
        booms[iboom] = (Boom){ x, y, 0.7f };
        iboom = (iboom + 1) % 32;
        return;
    }
}

/* chaque cellule joueur qui touche le boss lui enlève 1 PV et disparaît */
static void degatsBoss(void) {
    for (int dy = -ZB - 1; dy <= ZB + 1; dy++) for (int dx = -ZB - 1; dx <= ZB + 1; dx++) {
        unsigned char *c = &g[tore(bossy + dy)][tore(bossx + dx)];
        if (*c >= 1 && *c <= nj) { bossPV--; *c = 0; }
    }
}

/* ---------- Dessin ---------- */
static void dessinerCoeur(int x, int y, int c, Color col) {
    int px = 10 + x * c + c / 2, py = 20 + y * c + c / 2;
    float r = c < 8 ? 4.0f : c / 2.0f;
    DrawCircle(px - r / 2, py - r / 3, r * 0.6f, col);
    DrawCircle(px + r / 2, py - r / 3, r * 0.6f, col);
    DrawTriangle((Vector2){ px - r * 1.05f, py }, (Vector2){ px, py + r * 1.2f },
                 (Vector2){ px + r * 1.05f, py }, col);
}

static void dessinerCarte(Etat e) {
    int c = VUE / N;
    DrawRectangle(10, 20, N * c, N * c, (Color){ 25, 25, 35, 255 });
    BeginScissorMode(10, 20, N * c, N * c);
    for (int y = 0; y < N; y++) for (int x = 0; x < N; x++)
        if (g[y][x]) DrawRectangle(10 + x * c, 20 + y * c, c - 1, c - 1, COUL[g[y][x]]);
    if (e == PLACEMENT) {
        Color col = formeValide() ? COUL[joueur + 1] : GRAY;
        for (int y = 0; y < SH; y++) for (int x = 0; x < SW; x++)
            if (forme[joueur][y][x])
                DrawRectangle(10 + tore(cx + x - SW/2) * c, 20 + tore(cy + y - SH/2) * c,
                              c - 1, c - 1, Fade(col, 0.6f));
    }
    if (boss && e >= PLACEMENT) {
        int px = 10 + (bossx - ZB) * c, py = 20 + (bossy - ZB) * c, sz = (2 * ZB + 1) * c;
        float pulse = 0.5f + 0.5f * sinf((float)GetTime() * 4);
        DrawRectangleLines(px - c, py - c, sz + 2 * c, sz + 2 * c, Fade(PURPLE, 0.7f));   /* zone d'impact */
        DrawRectangle(px, py, sz, sz, (Color){ (unsigned char)(100 + 60 * pulse), 20, (unsigned char)(150 + 90 * pulse), 255 });
        DrawRectangle(px + sz / 5, py + sz / 4, sz / 5, sz / 5, WHITE);
        DrawRectangle(px + 3 * sz / 5, py + sz / 4, sz / 5, sz / 5, WHITE);
        DrawRectangle(px + sz / 4, py + 2 * sz / 3, sz / 2, sz / 8, BLACK);
    }
    int nbCoeurs = e == COEUR ? joueur : (e >= JEU ? nj : 0);
    for (int p = 0; p < nbCoeurs; p++)
        if (coeur[p].vivant) dessinerCoeur(coeur[p].x, coeur[p].y, c, COUL[p + 1]);
    if (e == COEUR)
        dessinerCoeur(cx, cy, c, coeurValide() ? COUL[joueur + 1] : GRAY);
    for (int i = 0; i < 32; i++) if (booms[i].t > 0) {
        int px = 10 + booms[i].x * c, py = 20 + booms[i].y * c;
        float r = (1.2f - booms[i].t) * 12 * c;
        DrawCircle(px, py, r, Fade(ORANGE, booms[i].t * 0.7f));
        DrawCircle(px, py, r / 2, Fade(YELLOW, booms[i].t));
        booms[i].t -= GetFrameTime() * 1.5f;
    }
    EndScissorMode();
}

static const char *NOM7[7] = { "Do", "Ré", "Mi", "Fa", "Sol", "La", "Si" };

static const char *txtNotes(const int *n, int cnt, char *buf) {
    buf[0] = 0;
    for (int i = 0; i < cnt; i++) { strcat(buf, NOM7[n[i]]); if (i < cnt - 1) strcat(buf, " "); }
    return buf;
}

static Color melange(Color a, Color b, float t) {
    return (Color){ (unsigned char)(a.r + (b.r - a.r) * t), (unsigned char)(a.g + (b.g - a.g) * t),
                    (unsigned char)(a.b + (b.b - a.b) * t), 255 };
}

static void dessinerMotif(const char *mo, int x, int y, int t, Color c) {
    int w = (int)strcspn(mo, "/"), h = ((int)strlen(mo) + 1) / (w + 1);
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++)
        if (mo[j * (w + 1) + i] == 'O') DrawRectangle(x + i * t, y + j * t, t - 1, t - 1, c);
}

static void dessinerMelodies(int haut) {
    for (int m = 0; m < NBM; m++) {
        Color c = (choisie >= 0 && choisie % NBM == m) ? YELLOW : LIGHTGRAY;
        DrawText(MEL[m].air, 60, haut + m * 30, 20, c);
        DrawText(MEL[m].partition, 330, haut + m * 30, 20, c);
        DrawText(MEL[m].nom, 770, haut + m * 30, 20, c);
    }
}

static void dessinerPiano(double reste) {
    static const char *lettres[TOUCHES] = { "Q","S","D","F","G","H","J","K","L","M" };
    char tmp[64];
    DrawText(TextFormat("Joueur %d : %.1f s", joueur + 1, reste), 60, 15, 40, COUL[joueur + 1]);
    DrawText("Chaque mélodie réussie ajoute une structure à placer (6 max). Entrée : valider.", 60, 68, 18, RAYWHITE);
    DrawText("Continuez l'air juste après pour faire évoluer la structure (F1 dans le menu : aide).", 60, 92, 18, LIGHTGRAY);
    dessinerMelodies(120);
    for (int x = 0; x < TOUCHES; x++) {
        int px = 60 + x * 72;
        DrawRectangle(px, 400, 66, 90, (Color){ 50, 50, 70, 255 });
        DrawText(lettres[x], px + 24, 410, 28, RAYWHITE);
        DrawText(NOM7[x % 7], px + 14, 450, 22, SKYBLUE);
    }
    if (attente >= 0)
        DrawText(TextFormat("Évolution possible ! Continuez : %s",
                 txtNotes(MEL[attente].suite + isuite, MEL[attente].ns - isuite, tmp)), 60, 510, 22, GREEN);
    DrawText("Notes :", 60, 580, 20, GRAY);
    for (int i = 0; i < njoue; i++) DrawText(NOM7[joue[i]], 150 + i * 50, 580, 20, RAYWHITE);
    for (int y = 0; y < SH; y++) for (int x = 0; x < SW; x++)
        DrawRectangle(775 + x * 5, 360 + y * 5, 4, 4,
            forme[joueur][y][x] ? COUL[joueur + 1] : (Color){ 30, 30, 45, 255 });
    DrawText(choisie < 0 ? "Aucune structure" : nomPiece(choisie), 775, 545, 22, YELLOW);
    DrawText(TextFormat("Structures gagnées : %d/%d", nel[joueur], MAXEL), 775, 600, 20, RAYWHITE);
}

/* point d'une fissure : rayon k, distance r */
static Vector2 ptVitre(int k, float r) {
    float a = k * 0.5712f + 0.3f + 0.2f * sinf(k * 12.9898f);
    float w = 4.0f * sinf(k * 7.1f + r * 0.35f);
    return (Vector2){ 940 + cosf(a) * r - sinf(a) * w, 50 + sinf(a) * r + cosf(a) * w };
}

static void dessinerVitre(float p) {
    float portee = p * 420;
    static const float anneaux[4] = { 40, 90, 150, 230 };
    DrawCircleGradient((Vector2){ 940, 50 }, 140 * p, Fade(WHITE, 0.14f), BLANK);
    for (int k = 0; k < 11; k++)
        for (float r = 15; r <= portee && r <= 420; r += 15) {
            if (k % 3 == 0 && r > 240) break;
            DrawLineEx(ptVitre(k, r - 15), ptVitre(k, r), 2.2f - r / 250.0f, Fade(WHITE, 0.75f));
        }
    for (int a = 0; a < 4; a++) if (anneaux[a] <= portee)
        for (int k = 0; k < 11; k++)
            DrawLineEx(ptVitre(k, anneaux[a]), ptVitre((k + 1) % 11, anneaux[a]), 1.2f, Fade(WHITE, 0.5f));
    DrawCircle(940, 50, 5 * p, Fade(WHITE, 0.9f));
}

static void dessinerMenu(void) {
    static const int goutte[6][2] = { {60,70}, {150,40}, {300,110}, {420,55}, {560,90}, {700,35} };
    Color titre = melange(SKYBLUE, (Color){ 150, 10, 16, 255 }, rouge);
    Color texte = melange(RAYWHITE, (Color){ 235, 200, 200, 255 }, rouge);
    ClearBackground(melange((Color){ 12, 12, 20, 255 }, (Color){ 36, 4, 6, 255 }, rouge));
    for (int i = 0; i < 6; i++) {   /* sang qui coule */
        int l = (int)(goutte[i][1] * rouge);
        DrawRectangle(goutte[i][0], 0, 5, l, (Color){ 120, 0, 0, 255 });
        DrawCircle(goutte[i][0] + 2, l, 5 * rouge, (Color){ 120, 0, 0, 255 });
    }
    DrawText(rouge > 0.5f ? "SYMPHONIE DE LA MORT" : "SYMPHONIE DE LA VIE", 200, 140, 48, titre);
    DrawText(TextFormat("Joueurs : < %d >   (Gauche/Droite)", nj), 270, 280, 26, texte);
    DrawText(TextFormat("Carte : %d x %d   (Haut/Bas)", N, N), 270, 340, 26, texte);
    DrawText(TextFormat("Minimum pour %d joueur(s) : %d", nj, tailleMin()), 270, 385, 20, GRAY);
    if (secret) DrawText("NIVEAU SECRET : les joueurs font équipe contre le boss", 200, 440, 22, RED);
    DrawText(secret ? "Entrée : affronter le boss   F1 : aide   Échap : quitter"
                    : "Entrée : jouer   F1 ou H : aide   Échap : quitter", 200, 520, 22,
             melange(YELLOW, (Color){ 255, 120, 90, 255 }, rouge));
    if (rouge > 0.02f) dessinerVitre(rouge);
    if (flash > 0) {
        DrawRectangle(0, 0, 1000, 720, Fade(WHITE, flash * 0.8f));
        flash -= GetFrameTime() * 1.5f;
    }
}

static void dessinerAide(int page) {
    static const char *regles[] = {
        "BUT : garder son coeur en vie. Le dernier coeur en vie gagne.",
        "",
        "1. COMPOSITION (15 s) : jouez des mélodies sur la rangée Q S D F G H J K L M.",
        "   Chaque mélodie réussie vous donne une structure à placer (6 maximum).",
        "2. ÉVOLUTION : juste après une mélodie, continuez l'air sans fausse note",
        "   et la structure évolue (voir la page suivante).",
        "3. PLACEMENT : flèches + Entrée, R / E pour tourner la pièce.",
        "   Gardez 10 cases d'écart avec les formes adverses.",
        "4. COEUR : à 3 cases maximum d'une de vos cellules vivantes.",
        "   Une cellule adverse qui l'occupe le détruit.",
        "5. COMBAT : règles de Conway, carte sans bord (comme Pacman).",
        "   Espace : pause, Haut/Bas : vitesse.",
        "6. COLLISION entre joueurs : explosion et 4 à 8 planeurs neutres.",
        "7. JOUEUR ÉLIMINÉ : ses cellules deviennent inertes (grises).",
        "   Un joueur bloqué 20 générations reçoit un renfort.",
        "",
        "Menu : Haut/Bas = taille de la carte, Gauche/Droite = nombre de joueurs." };
    char a[64];
    DrawText(page == 0 ? "AIDE : LES RÈGLES" : "AIDE : MÉLODIES ET ÉVOLUTIONS", 40, 20, 34, SKYBLUE);
    if (page == 0) {
        for (int i = 0; i < (int)(sizeof regles / sizeof *regles); i++)
            DrawText(regles[i], 40, 80 + i * 32, 20, RAYWHITE);
    } else {
        DrawText("Jouez l'air, puis continuez-le sans faute : la pièce évolue !", 40, 65, 18, LIGHTGRAY);
        for (int m = 0; m < NBM - 1; m++) {
            int y = 100 + m * 85;
            DrawText(MEL[m].air, 40, y, 22, YELLOW);
            DrawText(TextFormat("Jouer : %s", MEL[m].partition), 40, y + 26, 18, LIGHTGRAY);
            DrawText(TextFormat("Puis : %s", txtNotes(MEL[m].suite, MEL[m].ns, a)), 40, y + 50, 18, SKYBLUE);
            DrawText(TextFormat("%s -> %s", MEL[m].nom, EVO[m].nom), 440, y + 10, 20, RAYWHITE);
            dessinerMotif(MEL[m].motif, 750, y, 3, COUL[1]);
            DrawText(">", 805, y + 8, 24, GRAY);
            dessinerMotif(EVO[m].motif, 830, y, 3, COUL[3]);
        }
        DrawText(TextFormat("Longue mélodie : %s (pas d'évolution)", MEL[NBM - 1].nom), 40, 615, 18, LIGHTGRAY);
    }
    DrawText(page == 0 ? "Droite : page suivante" : "Gauche : page précédente", 40, 670, 18, GRAY);
    DrawText("Échap ou Entrée : retour au menu", 600, 670, 18, GRAY);
}

int main(void) {
    static const int clav[TOUCHES] = {   /* positions physiques (noms QWERTY) */
        KEY_A, KEY_S, KEY_D, KEY_F, KEY_G, KEY_H, KEY_J, KEY_K, KEY_L, KEY_SEMICOLON };
    static const int gamme[TOUCHES] = { 0, 2, 4, 5, 7, 9, 11, 12, 14, 16 };
    static const int KONAMI[10] = { KEY_UP, KEY_UP, KEY_DOWN, KEY_DOWN, KEY_LEFT,
                                    KEY_RIGHT, KEY_LEFT, KEY_RIGHT, KEY_B, KEY_A };
    /* riff du boss, en demi-tons au-dessus du Mi grave (3 variantes de mesure) */
    static const int mes[3][16] = {
        { 0,0,12,0,0,10,0,0,8,0,0,6,0,0,7,8 },
        { 0,0,12,0,0,10,0,0,8,0,0,6,6,6,7,8 },
        { 0,0,12,0,0,10,0,0,8,0,0,6,0,3,5,7 } };
    static const int ordre[8] = { 0, 0, 1, 0, 0, 1, 0, 2 };
    Etat etat = MENU;
    double debut = 0, accu = 0, delai = 0.12;
    bool pause = false, quitter = false;
    int ks = 0, page = 0;

    InitWindow(1000, 720, "Symphonie de la Vie");
    InitAudioDevice();
    SetExitKey(KEY_NULL);
    SetTargetFPS(60);
    for (int x = 0; x < TOUCHES; x++)
        notes[x] = synthese(261.63f * powf(2, gamme[x] / 12.0f), 0.35f, 0);
    for (int s = 0; s < 13; s++) notesBoss[s] = synthese(82.41f * powf(2, s / 12.0f), 0.17f, 2);
    sonBoom = synthese(0, 0.6f, 1);
    sonVitre = synthVitre();

    while (!quitter && !WindowShouldClose()) {
        bool entree = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
        int k;
        while ((k = GetKeyPressed())) {   /* Konami code (la touche "A" d'un AZERTY est le Q physique) */
            if (etat != MENU) { ks = 0; continue; }
            if (k == KONAMI[ks] || (ks == 9 && k == KEY_Q)) ks++;
            else ks = (k == KONAMI[0]);
            if (ks == 10) {
                secret = !secret; flash = 1; ks = 0;
                SetSoundPitch(sonVitre, secret ? 1.0f : 1.5f);   /* retour à la normale : plus aigu et plus court */
                PlaySound(sonVitre);
            }
        }
        if (IsKeyPressed(KEY_ESCAPE)) {
            if (etat == MENU) quitter = true;
            else etat = MENU;
        }
        int dx = appui(KEY_RIGHT) - appui(KEY_LEFT);
        int dy = appui(KEY_DOWN) - appui(KEY_UP);
        rouge += (secret ? 1 : -1) * GetFrameTime() / 1.6f;
        rouge = rouge < 0 ? 0 : rouge > 1 ? 1 : rouge;

        switch (etat) {
        case MENU: {
            int mini = secret ? 1 : 2;
            nj += dx;
            nj = nj < mini ? mini : nj > JMAX ? JMAX : nj;
            N -= dy * 5;
            N = N < tailleMin() ? tailleMin() : N > NMAX ? NMAX : N;
            if (IsKeyPressed(KEY_F1) || IsKeyPressed(KEY_H)) { etat = AIDE; page = 0; }
            else if (entree) {
                boss = secret;
                bossx = bossy = N / 2;
                memset(g, 0, sizeof g);
                memset(forme, 0, sizeof forme);
                memset(booms, 0, sizeof booms);
                joueur = 0; choisie = -1;
                etat = PRET;
            }
            break;
        }
        case AIDE:
            page += dx;
            page = page < 0 ? 0 : page > 1 ? 1 : page;
            if (entree) etat = MENU;
            break;
        case PRET:
            if (entree) {
                debut = GetTime(); njoue = 0; choisie = -1; attente = -1; nel[joueur] = 0;
                memset(forme[joueur], 0, sizeof forme[joueur]);
                etat = CREATION;
            }
            break;
        case CREATION:
            for (int x = 0; x < TOUCHES; x++)
                if (IsKeyPressed(clav[x])) {
                    PlaySound(notes[x]);
                    ecouter(x % 7);   /* une seule rangée : Do Ré Mi Fa Sol La Si Do Ré Mi */
                }
            if (entree || GetTime() - debut >= TEMPS) {
                if (!nel[joueur]) elems[joueur][nel[joueur]++] = GetRandomValue(0, NBM - 2);   /* hors longue mélodie */
                choisie = -1; attente = -1;
                if (++joueur < nj) etat = PRET;
                else { joueur = 0; idx = 0; charger(elems[0][0]); choisie = -1; cx = cy = N / 4; etat = PLACEMENT; }
            }
            break;
        case PLACEMENT:
            cx = tore(cx + dx); cy = tore(cy + dy);
            if (IsKeyPressed(KEY_R)) tourner(1);   /* sens horaire */
            if (IsKeyPressed(KEY_E)) tourner(3);   /* sens inverse */
            if (entree && formeValide()) {
                for (int y = 0; y < SH; y++) for (int x = 0; x < SW; x++)
                    if (forme[joueur][y][x])
                        g[tore(cy + y - SH/2)][tore(cx + x - SW/2)] = joueur + 1;
                centre[joueur] = (Coeur){ cx, cy, true };
                if (++idx < nel[joueur]) charger(elems[joueur][idx]);
                else {
                    idx = 0;
                    if (++joueur < nj) {
                        cx = tore(cx + N / 2); if (joueur == 2) cy = tore(cy + N / 2);
                        charger(elems[joueur][0]);
                    } else { joueur = 0; cx = centre[0].x; cy = centre[0].y; etat = COEUR; }
                    choisie = -1;
                }
            }
            break;
        case COEUR:
            cx = tore(cx + dx); cy = tore(cy + dy);
            if (entree && coeurValide()) {
                coeur[joueur] = (Coeur){ cx, cy, true };
                if (++joueur < nj) { cx = centre[joueur].x; cy = centre[joueur].y; }
                else {
                    gen = 0; memset(hist, 0, sizeof hist); memset(fige, 0, sizeof fige);
                    accu = 0; pause = true; etat = JEU;
                    if (boss) { bossPVmax = bossPV = PV_BOSS * nj; tBoss = 0; noteBoss = 0; delai = 0.1; }
                }
            }
            break;
        case JEU:
            if (IsKeyPressed(KEY_SPACE)) pause = !pause;
            if (!boss) {
                delai += dy * 0.02;
                delai = delai < 0.02 ? 0.02 : delai > 0.5 ? 0.5 : delai;
            }
            if (!pause) {
                accu += GetFrameTime();
                if (boss) {   /* le boss joue son riff ; toutes les 6 notes, une forme apparaît */
                    tBoss += GetFrameTime();
                    int cible = (int)(tBoss / DNOTE);
                    while (noteBoss < cible && noteBoss < NOTES_BOSS) {
                        PlaySound(notesBoss[mes[ordre[(noteBoss / 16) % 8]][noteBoss % 16]]);
                        noteBoss++;
                        if (noteBoss % 6 == 0) for (int i = 0; i < 1 + (nj >= 3); i++) invoquer();
                    }
                }
            }
            if (accu >= delai) {
                accu = 0;
                generation();
                relancer();
                if (boss) degatsBoss();
                if (terminee()) etat = FIN;
            }
            break;
        case FIN:
            if (entree) {
                if (boss) {   /* nouvel essai : mêmes mélodies, on replace tout */
                    memset(g, 0, sizeof g);
                    memset(booms, 0, sizeof booms);
                    joueur = 0; idx = 0; charger(elems[0][0]); choisie = -1;
                    cx = cy = N / 4; etat = PLACEMENT;
                } else etat = MENU;
            }
            break;
        }

        BeginDrawing();
        ClearBackground((Color){ 12, 12, 20, 255 });
        if (etat == MENU) {
            dessinerMenu();
        } else if (etat == AIDE) {
            dessinerAide(page);
        } else if (etat == PRET) {
            DrawText(TextFormat("Joueur %d, à vous !", joueur + 1), 300, 250, 44, COUL[joueur + 1]);
            DrawText(boss ? "Niveau secret : posez les armes qui vaincront le boss. Entrée : lancer les 15 s"
                          : "Les autres ne regardent pas. Entrée : lancer les 15 s", 150, 320, 22, LIGHTGRAY);
            dessinerMelodies(430);
        } else if (etat == CREATION) {
            double r = TEMPS - (GetTime() - debut);
            dessinerPiano(r > 0 ? r : 0);
        } else {
            dessinerCarte(etat);
            if (etat == PLACEMENT || etat == COEUR) {
                DrawText(TextFormat("Joueur %d", joueur + 1), 720, 40, 32, COUL[joueur + 1]);
                DrawText(etat == PLACEMENT ? TextFormat("Forme %d/%d : %s", idx + 1, nel[joueur], nomPiece(elems[joueur][idx]))
                                           : "Placez le coeur", 720, 90, 20, RAYWHITE);
                DrawText("Flèches + Entrée", 720, 130, 20, LIGHTGRAY);
                DrawText(etat == PLACEMENT ? "Gris : trop près" : "Gris : interdit", 720, 160, 20, GRAY);
                if (etat == PLACEMENT) {
                    DrawText("R : tourner", 720, 200, 20, YELLOW);
                    DrawText("E : sens inverse", 720, 230, 20, YELLOW);
                }
            } else if (boss) {
                int pv = bossPV > 0 ? bossPV : 0;
                DrawText("BOSS", 720, 25, 30, PURPLE);
                DrawRectangle(720, 65, 250, 18, DARKGRAY);
                DrawRectangle(720, 65, (int)(250.0f * pv / bossPVmax), 18, PURPLE);
                DrawText(TextFormat("%d / %d PV", pv, bossPVmax), 720, 88, 18, LIGHTGRAY);
                DrawText("Musique", 720, 125, 18, LIGHTGRAY);
                DrawRectangle(720, 148, 250, 12, DARKGRAY);
                DrawRectangle(720, 148, (int)(250.0f * noteBoss / NOTES_BOSS), 12, ORANGE);
                DrawText(TextFormat("Temps restant : %d s", (int)((NOTES_BOSS - noteBoss) * DNOTE)), 720, 168, 18, LIGHTGRAY);
                for (int p = 0; p < nj; p++)
                    DrawText(TextFormat("J%d : %s", p + 1, coeur[p].vivant ? "en vie" : "éliminé"),
                             720, 215 + p * 30, 22, COUL[p + 1]);
                DrawText("Espace : lancer/pause", 720, 350, 18, LIGHTGRAY);
                DrawText("Touchez le boss avec vos cellules !", 720, 375, 16, GRAY);
                if (etat == FIN) {
                    DrawText(bossPV <= 0 ? "VICTOIRE !" : "DÉFAITE...", 720, 430, 32, bossPV <= 0 ? GREEN : RED);
                    DrawText("Entrée : réessayer", 720, 480, 20, YELLOW);
                    DrawText("Échap : menu", 720, 510, 20, LIGHTGRAY);
                }
            } else {
                DrawText(TextFormat("Génération %d", gen), 720, 40, 24, RAYWHITE);
                for (int p = 0; p < nj; p++)
                    DrawText(TextFormat("J%d : %s", p + 1, coeur[p].vivant ? "en vie" : "éliminé"),
                             720, 100 + p * 34, 24, COUL[p + 1]);
                DrawText("Espace : lancer/pause", 720, 280, 20, LIGHTGRAY);
                DrawText("Haut/Bas : vitesse", 720, 310, 20, LIGHTGRAY);
                if (etat == FIN) {
                    DrawText(gagnant >= 0 ? TextFormat("Joueur %d gagne !", gagnant + 1) : "Match nul !",
                             720, 400, 28, gagnant >= 0 ? COUL[gagnant + 1] : RAYWHITE);
                    DrawText("Entrée : menu", 720, 450, 20, YELLOW);
                }
            }
        }
        EndDrawing();
    }
    CloseAudioDevice();
    CloseWindow();
    return 0;
}
