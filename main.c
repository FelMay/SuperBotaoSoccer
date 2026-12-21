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

typedef struct {
char nome[16];
uint8_t r1, g1, b1;
uint8_t r2, g2, b2;
int tipo_escudo;
} Time;

Time times[6] = {
{"REAL SUL", 15, 130, 235, 255, 255, 255, 0},
{"ATLETICO FC", 220, 25, 25, 15, 15, 15, 1},
{"UNIAO VERDE", 20, 150, 50, 240, 210, 20, 2},
{"ESTRELA SC", 25, 25, 30, 245, 245, 245, 3},
{"AURORA EC", 245, 120, 15, 30, 40, 120, 0},
{"IMPERIO FC", 130, 25, 180, 255, 255, 255, 2}
};

typedef struct {
char nome[14];
int x[4];
int y[4];
} Formacao;

Formacao formacoes[6] = {
{"2-2 QUADRADO", {45, 45, 110, 110}, {65, 175, 65, 175}},
{"1-2-1 LOSANGO", {35, 80, 80, 125}, {120, 55, 185, 120}},
{"3-1 RETRANCA", {40, 40, 40, 115}, {50, 120, 190, 120}},
{"1-3 ATAQUE", {35, 105, 105, 105},{120, 50, 120, 190}},
{"2-1-1 MISTO", {45, 45, 85, 125}, {70, 170, 120, 120}},
{"4-0 PAREDAO", {55, 55, 55, 55}, {45, 95, 145, 195}}
};

const int tempos_opcoes[4] = {3, 5, 7, 10};
const char* nomes_clima[6] = {"AUTOMATICO", "DIA CLARO", "NOITE", "CHUVA", "NEVE", "VENTO"};
const char* nomes_modo[3] = {"1 JOGADOR VS CPU", "2 JOGADORES", "TORNEIO MATA-MATA"};

int estado = 0;
int modo_jogo = 0;
int sel_time1 = 0, sel_time2 = 1;
int sel_form1 = 0, sel_form2 = 1;
int sel_tempo = 0;
int sel_clima_menu = 0;
int cursor_menu = 0;

int fase_torneio = 0;
int rivais_torneio[3];

int placar1 = 0, placar2 = 0;
int frames_restantes = 0;
int turno = 1;
int batedor_idx = 3;
int movs_goleiro = 0;
int bola_em_movimento = 0;
int timer_evento = 0;
int tipo_comemoracao = 0;
int ultimo_marcador = 1;

int em_penaltis = 0;
int pen_placar1 = 0, pen_placar2 = 0;
int pen_cobrancas1 = 0, pen_cobrancas2 = 0;

int clima_atual = 1;
int vento_vx = 0, vento_vy = 0;
int part_x[24], part_y[24];

int gol1_y = 95, gol2_y = 95;
const int GOL_W = 8;
const int GOL_H = 38;

int bola_x10 = 1600, bola_y10 = 1200;
int bola_vx10 = 0, bola_vy10 = 0;
int mira_angulo = 0;

void draw_rect(int x, int y, int w, int h, uint8_t r, uint8_t g, uint8_t b, int layer) {
if (x < -20 || x > SCREEN_X + 20 || y < -20 || y > SCREEN_Y + 20) return;
TILE t = (TILE)nextpri;
setTile(t);
setXY0(t, x, y);
setWH(t, w, h);
setRGB0(t, r, g, b);
addPrim(ot[db] + layer, t);
nextpri += sizeof(TILE);
}

void draw_escudo(int x, int y, int id_time, int layer) {
Time tm = times[id_time];
draw_rect(x - 1, y - 1, 18, 20, 255, 255, 255, layer);
draw_rect(x, y, 16, 18, tm.r1, tm.g1, tm.b1, layer);
if (tm.tipo_escudo == 0) {
draw_rect(x + 4, y, 3, 18, tm.r2, tm.g2, tm.b2, layer);
draw_rect(x + 10, y, 3, 18, tm.r2, tm.g2, tm.b2, layer);
} else if (tm.tipo_escudo == 1) {
draw_rect(x + 8, y, 8, 18, tm.r2, tm.g2, tm.b2, layer);
} else if (tm.tipo_escudo == 2) {
draw_rect(x, y + 6, 16, 6, tm.r2, tm.g2, tm.b2, layer);
} else {
draw_rect(x + 6, y, 4, 18, tm.r2, tm.g2, tm.b2, layer);
draw_rect(x, y + 7, 16, 4, tm.r2, tm.g2, tm.b2, layer);
}
}

void sortear_vento() {
int dir = rand() % 8;
int vx_opts[8] = { 4, -4, 0, 0, 3, -3, 3, -3};
int vy_opts[8] = { 0, 0, 4, -4, 3, 3, -3, -3};
vento_vx = vx_opts[dir];
vento_vy = vy_opts[dir];
}

void aplicar_clima(int novo_clima) {
clima_atual = novo_clima;
if (clima_atual == 5) sortear_vento();
else { vento_vx = 0; vento_vy = 0; }
}

void init_graphics() {
ResetGraph(0);
SetDefDispEnv(&disp[0], 0, 0, SCREEN_X, SCREEN_Y);
SetDefDispEnv(&disp[1], 0, SCREEN_Y, SCREEN_X, SCREEN_Y);
SetDefDrawEnv(&draw[0], 0, SCREEN_Y, SCREEN_X, SCREEN_Y);
SetDefDrawEnv(&draw[1], 0, 0, SCREEN_X, SCREEN_Y);

setRGB0(&draw[0], 20, 95, 35);
setRGB0(&draw[1], 20, 95, 35);
draw[0].isbg = 1;
draw[1].isbg = 1;

PutDispEnv(&disp[0]);
PutDrawEnv(&draw[0]);

InitPAD(padbuff[0], 34, padbuff[1], 34);
StartPAD();
ChangeClearPAD(1);

FntLoad(960, 0);
FntOpen(8, 6, 304, 228, 0, 640);

for (int i = 0; i < 24; i++) {
part_x[i] = rand() % SCREEN_X;
part_y[i] = rand() % SCREEN_Y;
}
}

void posicionar_bola_no_batedor() {
if (em_penaltis) {
bola_x10 = (turno == 1) ? 2350 : 850;
bola_y10 = 1270;
return;
}
if (turno == 1) {
bola_x10 = (15 + formacoes[sel_form1].x[batedor_idx] + 12) * 10;
bola_y10 = formacoes[sel_form1].y[batedor_idx] * 10;
} else {
bola_x10 = ((SCREEN_X - 15 - formacoes[sel_form2].x[batedor_idx]) - 12) * 10;
bola_y10 = formacoes[sel_form2].y[batedor_idx] * 10;
}
}

void reset_bola_turno(int proximo_turno) {
turno = proximo_turno;
movs_goleiro = 0;
bola_em_movimento = 0;
bola_vx10 = 0;
bola_vy10 = 0;
mira_angulo = 0;
batedor_idx = 3;
if (em_penaltis) {
gol1_y = 108;
gol2_y = 108;
}
posicionar_bola_no_batedor();
}

void iniciar_partida() {
placar1 = 0;
placar2 = 0;
em_penaltis = 0;
pen_placar1 = 0; pen_placar2 = 0;
pen_cobrancas1 = 0; pen_cobrancas2 = 0;
frames_restantes = tempos_opcoes[sel_tempo] * 60 * 60;
gol1_y = 108;
gol2_y = 108;
if (sel_clima_menu == 0) aplicar_clima((rand() % 5) + 1);
else aplicar_clima(sel_clima_menu);
reset_bola_turno(1);
play_sfx(2);
estado = 1;
}

void iniciar_torneio() {
fase_torneio = 0;
int count = 0;
for (int i = 0; i < 6 && count < 3; i++) {
if (i != sel_time1) rivais_torneio[count++] = i;
}
sel_time2 = rivais_torneio[0];
sel_form2 = rand() % 6;
estado = 5;
}

void draw_setas_mira(int bx, int by, int dir_x, int angulo) {
if (em_penaltis) return;

int dx1 = bx + (dir_x * 12);
int dy1 = by + (angulo * 5);
int dx2 = bx + (dir_x * 22);
int dy2 = by + (angulo * 10);

draw_rect(dx1, dy1, 4, 4, 255, 240, 0, 3);
draw_rect(dx1 - dir_x * 2, dy1 - 2, 2, 8, 255, 240, 0, 3);

draw_rect(dx2, dy2, 4, 4, 255, 160, 0, 3);
draw_rect(dx2 - dir_x * 2, dy2 - 2, 2, 8, 255, 160, 0, 3);
}

void draw_mapa_controles() {
draw_rect(0, 0, SCREEN_X, SCREEN_Y, 15, 25, 35, 15);
FntPrint(-1, " MAPA DE CONTROLES - PS1\n\n");

draw_rect(85, 65, 150, 55, 170, 175, 180, 10);
draw_rect(70, 80, 30, 65, 150, 155, 160, 11);
draw_rect(220, 80, 30, 65, 150, 155, 160, 11);

draw_rect(85, 57, 32, 7, 90, 95, 100, 9);
draw_rect(203, 57, 32, 7, 90, 95, 100, 9);

draw_rect(102, 78, 10, 28, 40, 40, 45, 8);
draw_rect(93, 87, 28, 10, 40, 40, 45, 8);

draw_rect(142, 92, 12, 5, 50, 50, 55, 8);
draw_rect(166, 92, 12, 5, 50, 50, 55, 8);

draw_rect(208, 75, 9, 9, 40, 190, 130, 8);
draw_rect(221, 87, 9, 9, 220, 60, 60, 8);
draw_rect(208, 99, 9, 9, 90, 140, 230, 8);
draw_rect(195, 87, 9, 9, 210, 110, 180, 8);

FntPrint(-1, "\n\n\n\n\n\n\n\n\n");
FntPrint(-1, " [L1 / R1] : TROCAR JOGADOR DO CHUTE\n");
FntPrint(-1, " [SETAS C/B] : MIRAR CHUTE / MOVER GOLEIRO\n");
FntPrint(-1, " [BOTAO X] : CHUTAR A BOLA / CONFIRMAR\n");
FntPrint(-1, " [TRIANGULO] : VOLTAR / ABRIR ESTE MAPA\n");
FntPrint(-1, " [START] : PAUSAR OU REINICIAR\n\n");
FntPrint(-1, " APERTE TRIANGULO OU X PARA VOLTAR");
}

int main() {
PADTYPE *pad1, *pad2;
int frame_count = 0;
init_graphics();
init_audio();

while (1) {
frame_count++;
ClearOTagR(ot[db], 16);
nextpri = pribuff[db];

pad1 = (PADTYPE*)padbuff[0];
pad2 = (PADTYPE*)padbuff[1];
uint16_t b1 = (pad1->stat == 0) ? ~pad1->btn : 0;
uint16_t b2 = (pad2->stat == 0) ? ~pad2->btn : 0;
uint16_t p1 = b1 & ~old_btn1;
uint16_t p2 = b2 & ~old_btn2;
old_btn1 = b1;
old_btn2 = b2;

if (estado == 0) {
draw_rect(0, 0, SCREEN_X, SCREEN_Y, 15, 45, 25, 15);
draw_escudo(45, 30, sel_time1, 5);
draw_escudo(255, 30, sel_time2, 5);

FntPrint(-1, " SUPER BOTAO SOCCER - PS1\n\n");
FntPrint(-1, " %c MODO: %s\n", (cursor_menu == 0) ? '>' : ' ', nomes_modo[modo_jogo]);
FntPrint(-1, " %c TIME CASA: %s\n", (cursor_menu == 1) ? '>' : ' ', times[sel_time1].nome);
FntPrint(-1, " %c FORM. CASA: %s\n", (cursor_menu == 2) ? '>' : ' ', formacoes[sel_form1].nome);
if (modo_jogo != 2) {
FntPrint(-1, " %c TIME FORA: %s\n", (cursor_menu == 3) ? '>' : ' ', times[sel_time2].nome);
FntPrint(-1, " %c FORM. FORA: %s\n", (cursor_menu == 4) ? '>' : ' ', formacoes[sel_form2].nome);
} else {
FntPrint(-1, " TIME FORA: (SORTEIO TORNEIO)\n");
FntPrint(-1, " FORM. FORA: (SORTEIO TORNEIO)\n");
}
FntPrint(-1, " %c DURACAO: %d MINUTOS\n", (cursor_menu == 5) ? '>' : ' ', tempos_opcoes[sel_tempo]);
FntPrint(-1, " %c CLIMA: %s\n", (cursor_menu == 6) ? '>' : ' ', nomes_clima[sel_clima_menu]);
FntPrint(-1, " %c [ MAPA DOS CONTROLES ]\n", (cursor_menu == 7) ? '>' : ' ');
FntPrint(-1, " %c [ INICIAR JOGO ]\n", (cursor_menu == 8) ? '>' : ' ');

if (p1 & PAD_DOWN) cursor_menu = (cursor_menu + 1) % 9;
if (p1 & PAD_UP) cursor_menu = (cursor_menu + 8) % 9;

if (p1 & (PAD_RIGHT | PAD_LEFT)) {
int dir = (p1 & PAD_RIGHT) ? 1 : -1;
if (cursor_menu == 0) modo_jogo = (modo_jogo + dir + 3) % 3;
if (cursor_menu == 1) sel_time1 = (sel_time1 + dir + 6) % 6;
if (cursor_menu == 2) sel_form1 = (sel_form1 + dir + 6) % 6;
if (cursor_menu == 3 && modo_jogo != 2) sel_time2 = (sel_time2 + dir + 6) % 6;
estado = 5;
}
} else if (modo_jogo == 2 && !venceu1) {
FntPrint(-1, "\n\n VOCE FOI ELIMINADO DO TORNEIO!\n\n");
FntPrint(-1, " APERTE START PARA O MENU");
if (p1 & PAD_START) estado = 0;
} else {
draw_escudo(152, 95, campeao, 4);
int brilho = ((frame_count / 10) % 2) * 40;
draw_rect(154, 122, 12, 10, 255, 215 + brilho / 2, 0, 3);
draw_rect(158, 132, 4, 6, 255, 215, 0, 3);
draw_rect(152, 138, 16, 4, 200, 150, 0, 3);
for (int c = 0; c < 12; c++) {
draw_rect(40 + (c * 21), 40 + ((frame_count * 2 + c * 17) % 150), 3, 3,
times[campeao].r1, times[campeao].g1, times[campeao].b1, 2);
}
FntPrint(-1, "\n\n\n\n\n CAMPEAO: %s!\n", times[campeao].nome);
FntPrint(-1, " APERTE START PARA VOLTAR");
if (p1 & PAD_START) estado = 0;
}
}
FntFlush(-1);
DrawSync(0);
VSync(0);
PutDispEnv(&disp[db]);
PutDrawEnv(&draw[db]);
SetDispMask(1);
DrawOTag(ot[db] + 15);
db = !db;
}
return 0;
}
