#include <sys/types.h>
#include <stdio.h>
#include <stdlib.h>
#include <psxgpu.h>
#include <psxpad.h>
#include <psxapi.h>
#include "audio.h"

#define SCREEN_X 320
#define SCREEN_Y 240

DISPENV disp[2];
DRAWENV draw[2];
int db = 0;
u_long ot[2][16];
char pribuff[2][65536];
char *nextpri;
char padbuff[2][34];
uint16_t old_btn1 = 0, old_btn2 = 0;

typedef struct { char nome[16]; uint8_t r1, g1, b1; uint8_t r2, g2, b2; int tipo_escudo; } Time;
Time times[6] = {
    {"REAL SUL",    15, 130, 235, 255, 255, 255, 0},
    {"ATLETICO FC", 220, 25,  25,  15,  15,  15, 1},
    {"UNIAO VERDE",  20, 150, 50, 240, 210,  20, 2},
    {"ESTRELA SC",   25,  25, 30, 245, 245, 245, 3},
    {"AURORA EC",   245, 120, 15,  30,  40, 120, 0},
    {"IMPERIO FC",  130,  25, 180, 255, 255, 255, 2}
};

typedef struct { char nome[14]; int x[4]; int y[4]; } Formacao;
Formacao formacoes[6] = {
    {"2-2 QUADRADO",  {45, 45, 110, 110}, {65, 175, 65, 175}},
    {"1-2-1 LOSANGO", {35, 80,  80, 125}, {120, 55, 185, 120}},
    {"3-1 RETRANCA",  {40, 40,  40, 115}, {50, 120, 190, 120}},
    {"1-3 ATAQUE",    {35, 105, 105, 105},{120, 50, 120, 190}},
    {"2-1-1 MISTO",   {45, 45,  85, 125}, {70, 170, 120, 120}},
    {"4-0 PAREDAO",   {55, 55,  55,  55}, {45, 95, 145, 195}}
};

const int tempos_opcoes[4] = {3, 5, 7, 10};
const char* nomes_clima[6] = {"AUTOMATICO", "DIA CLARO", "NOITE", "CHUVA", "NEVE", "VENTO"};
const char* nomes_modo[3] = {"1 JOGADOR VS CPU", "2 JOGADORES", "TORNEIO MATA-MATA"};

int estado = 0, modo_jogo = 0, sel_time1 = 0, sel_time2 = 1, sel_form1 = 0, sel_form2 = 1;
int sel_tempo = 0, sel_clima_menu = 0, cursor_menu = 0, fase_torneio = 0, rivais_torneio[3];
int placar1 = 0, placar2 = 0, frames_restantes = 0, turno = 1, batedor_idx = 3, movs_goleiro = 0;
int bola_em_movimento = 0, timer_evento = 0, tipo_comemoracao = 0, ultimo_marcador = 1;
int em_penaltis = 0, pen_placar1 = 0, pen_placar2 = 0, pen_cobrancas1 = 0, pen_cobrancas2 = 0;
int clima_atual = 1, vento_vx = 0, vento_vy = 0, part_x[24], part_y[24], gol1_y = 95, gol2_y = 95;
const int GOL_W = 8, GOL_H = 38;
int bola_x10 = 1600, bola_y10 = 1200, bola_vx10 = 0, bola_vy10 = 0, mira_angulo = 0;

void draw_rect(int x, int y, int w, int h, uint8_t r, uint8_t g, uint8_t b, int layer) {
    if (x < -20 || x > SCREEN_X + 20 || y < -20 || y > SCREEN_Y + 20) return;
    TILE *t = (TILE*)nextpri; setTile(t); setXY0(t, x, y); setWH(t, w, h); setRGB0(t, r, g, b);
    addPrim(ot[db] + layer, t); nextpri += sizeof(TILE);
}

void draw_escudo(int x, int y, int id_time, int layer) {
    Time tm = times[id_time];
    draw_rect(x - 1, y - 1, 18, 20, 255, 255, 255, layer);
    draw_rect(x, y, 16, 18, tm.r1, tm.g1, tm.b1, layer);
    if (tm.tipo_escudo == 0) { draw_rect(x + 4, y, 3, 18, tm.r2, tm.g2, tm.b2, layer); draw_rect(x + 10, y, 3, 18, tm.r2, tm.g2, tm.b2, layer); }
    else if (tm.tipo_escudo == 1) draw_rect(x + 8, y, 8, 18, tm.r2, tm.g2, tm.b2, layer);
    else if (tm.tipo_escudo == 2) draw_rect(x, y + 6, 16, 6, tm.r2, tm.g2, tm.b2, layer);
    else { draw_rect(x + 6, y, 4, 18, tm.r2, tm.g2, tm.b2, layer); draw_rect(x, y + 7, 16, 4, tm.r2, tm.g2, tm.b2, layer); }
}

void sortear_vento() {
    int dir = rand() % 8;
    int vx_opts[8] = {4, -4, 0, 0, 3, -3, 3, -3}, vy_opts[8] = {0, 0, 4, -4, 3, 3, -3, -3};
    vento_vx = vx_opts[dir]; vento_vy = vy_opts[dir];
}

void aplicar_clima(int novo_clima) {
    clima_atual = novo_clima;
    if (clima_atual == 5) sortear_vento(); else { vento_vx = 0; vento_vy = 0; }
}

void init_graphics() {
    ResetGraph(0);
    SetDefDispEnv(&disp[0], 0, 0, SCREEN_X, SCREEN_Y); SetDefDispEnv(&disp[1], 0, SCREEN_Y, SCREEN_X, SCREEN_Y);
    SetDefDrawEnv(&draw[0], 0, SCREEN_Y, SCREEN_X, SCREEN_Y); SetDefDrawEnv(&draw[1], 0, 0, SCREEN_X, SCREEN_Y);
    setRGB0(&draw[0], 20, 95, 35); setRGB0(&draw[1], 20, 95, 35);
    draw[0].isbg = 1; draw[1].isbg = 1;
    PutDispEnv(&disp[0]); PutDrawEnv(&draw[0]);
    InitPAD(padbuff[0], 34, padbuff[1], 34); StartPAD(); ChangeClearPAD(1);
    FntLoad(960, 0); FntOpen(8, 6, 304, 228, 0, 640);
    for (int i = 0; i < 24; i++) { part_x[i] = rand() % SCREEN_X; part_y[i] = rand() % SCREEN_Y; }
}

void posicionar_bola_no_batedor() {
    if (em_penaltis) { bola_x10 = (turno == 1) ? 2350 : 850; bola_y10 = 1270; return; }
    if (turno == 1) { bola_x10 = (15 + formacoes[sel_form1].x[batedor_idx] + 12) * 10; bola_y10 = formacoes[sel_form1].y[batedor_idx] * 10; }
    else { bola_x10 = ((SCREEN_X - 15 - formacoes[sel_form2].x[batedor_idx]) - 12) * 10; bola_y10 = formacoes[sel_form2].y[batedor_idx] * 10; }
}

void reset_bola_turno(int proximo_turno) {
    turno = proximo_turno; movs_goleiro = 0; bola_em_movimento = 0; bola_vx10 = 0; bola_vy10 = 0; mira_angulo = 0; batedor_idx = 3;
    if (em_penaltis) { gol1_y = 108; gol2_y = 108; }
    posicionar_bola_no_batedor();
}

void iniciar_partida() {
    placar1 = 0; placar2 = 0; em_penaltis = 0; pen_placar1 = 0; pen_placar2 = 0; pen_cobrancas1 = 0; pen_cobrancas2 = 0;
    frames_restantes = tempos_opcoes[sel_tempo] * 60 * 60; gol1_y = 108; gol2_y = 108;
    if (sel_clima_menu == 0) aplicar_clima((rand() % 5) + 1); else aplicar_clima(sel_clima_menu);
    reset_bola_turno(1); play_sfx(2); estado = 1;
}

void iniciar_torneio() {
    fase_torneio = 0; int count = 0;
    for (int i = 0; i < 6 && count < 3; i++) if (i != sel_time1) rivais_torneio[count++] = i;
    sel_time2 = rivais_torneio[0]; sel_form2 = rand() % 6; estado = 5;
}

void draw_setas_mira(int bx, int by, int dir_x, int angulo) {
    if (em_penaltis) return;
    int dx1 = bx + (dir_x * 12), dy1 = by + (angulo * 5), dx2 = bx + (dir_x * 22), dy2 = by + (angulo * 10);
    draw_rect(dx1, dy1, 4, 4, 255, 240, 0, 3); draw_rect(dx1 - dir_x * 2, dy1 - 2, 2, 8, 255, 240, 0, 3);
    draw_rect(dx2, dy2, 4, 4, 255, 160, 0, 3); draw_rect(dx2 - dir_x * 2, dy2 - 2, 2, 8, 255, 160, 0, 3);
}

void draw_mapa_controles() {
    draw_rect(0, 0, SCREEN_X, SCREEN_Y, 15, 25, 35, 15);
    FntPrint(-1, " MAPA DE CONTROLES - PS1\n\n");
    draw_rect(85, 65, 150, 55, 170, 175, 180, 10); draw_rect(70, 80, 30, 65, 150, 155, 160, 11); draw_rect(220, 80, 30, 65, 150, 155, 160, 11);
    draw_rect(85, 57, 32, 7, 90, 95, 100, 9); draw_rect(203, 57, 32, 7, 90, 95, 100, 9);
    draw_rect(102, 78, 10, 28, 40, 40, 45, 8); draw_rect(93, 87, 28, 10, 40, 40, 45, 8);
    draw_rect(142, 92, 12, 5, 50, 50, 55, 8); draw_rect(166, 92, 12, 5, 50, 50, 55, 8);
    draw_rect(208, 75, 9, 9, 40, 190, 130, 8); draw_rect(221, 87, 9, 9, 220, 60, 60, 8);
    draw_rect(208, 99, 9, 9, 90, 140, 230, 8); draw_rect(195, 87, 9, 9, 210, 110, 180, 8);
    FntPrint(-1, "\n\n\n\n\n\n\n\n\n [L1 / R1] : TROCAR JOGADOR DO CHUTE\n [SETAS C/B] : MIRAR CHUTE / MOVER GOLEIRO\n [BOTAO X] : CHUTAR A BOLA / CONFIRMAR\n [TRIANGULO] : VOLTAR / ABRIR ESTE MAPA\n [START] : PAUSAR OU REINICIAR\n\n APERTE TRIANGULO OU X PARA VOLTAR");
}
