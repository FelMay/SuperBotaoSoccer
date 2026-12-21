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
    {"REAL SUL", 15, 130, 235, 255, 255, 255, 0}, {"ATLETICO FC", 220, 25, 25, 15, 15, 15, 1},
    {"UNIAO VERDE", 20, 150, 50, 240, 210, 20, 2}, {"ESTRELA SC", 25, 25, 30, 245, 245, 245, 3},
    {"AURORA EC", 245, 120, 15, 30, 40, 120, 0}, {"IMPERIO FC", 130, 25, 180, 255, 255, 255, 2}
};

typedef struct { char nome[14]; int x[4]; int y[4]; } Formacao;
Formacao formacoes[6] = {
    {"2-2 QUADRADO", {45, 45, 110, 110}, {65, 175, 65, 175}}, {"1-2-1 LOSANGO", {35, 80, 80, 125}, {120, 55, 185, 120}},
    {"3-1 RETRANCA", {40, 40, 40, 115}, {50, 120, 190, 120}}, {"1-3 ATAQUE", {35, 105, 105, 105}, {120, 50, 120, 190}},
    {"2-1-1 MISTO", {45, 45, 85, 125}, {70, 170, 120, 120}}, {"4-0 PAREDAO", {55, 55, 55, 55}, {45, 95, 145, 195}}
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
    TILE *t = (TILE*)nextpri;
    setTile(t); setXY0(t, x, y); setWH(t, w, h); setRGB0(t, r, g, b);
    addPrim(ot[db] + layer, t);
    nextpri += sizeof(TILE);
}

void draw_escudo(int x, int y, int id_time, int layer) {
    Time tm = times[id_time];
    draw_rect(x - 1, y - 1, 18, 20, 255, 255, 255, layer); draw_rect(x, y, 16, 18, tm.r1, tm.g1, tm.b1, layer);
    if (tm.tipo_escudo == 0) { draw_rect(x + 4, y, 3, 18, tm.r2, tm.g2, tm.b2, layer); draw_rect(x + 10, y, 3, 18, tm.r2, tm.g2, tm.b2, layer); }
    else if (tm.tipo_escudo == 1) draw_rect(x + 8, y, 8, 18, tm.r2, tm.g2, tm.b2, layer);
    else if (tm.tipo_escudo == 2) draw_rect(x, y + 6, 16, 6, tm.r2, tm.g2, tm.b2, layer);
    else { draw_rect(x + 6, y, 4, 18, tm.r2, tm.g2, tm.b2, layer); draw_rect(x, y + 7, 16, 4, tm.r2, tm.g2, tm.b2, layer); }
}

void sortear_vento() {
    int dir = rand() % 8, vx_opts[8] = {4, -4, 0, 0, 3, -3, 3, -3}, vy_opts[8] = {0, 0, 4, -4, 3, 3, -3, -3};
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
    draw[0].isbg = 1; draw[1].isbg = 1; PutDispEnv(&disp[0]); PutDrawEnv(&draw[0]);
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

int main() {
    PADTYPE *pad1, *pad2; int frame_count = 0; init_graphics(); init_audio();
    while (1) {
        frame_count++; ClearOTagR(ot[db], 16); nextpri = pribuff[db];
        pad1 = (PADTYPE*)padbuff[0]; pad2 = (PADTYPE*)padbuff[1];
        uint16_t b1 = (pad1->stat == 0) ? ~pad1->btn : 0, b2 = (pad2->stat == 0) ? ~pad2->btn : 0;
        uint16_t p1 = b1 & ~old_btn1, p2 = b2 & ~old_btn2; old_btn1 = b1; old_btn2 = b2;
        if (estado == 0) {
            draw_rect(0, 0, SCREEN_X, SCREEN_Y, 15, 45, 25, 15);
            draw_escudo(45, 30, sel_time1, 5); draw_escudo(255, 30, sel_time2, 5);
            FntPrint(-1, " SUPER BOTAO SOCCER - PS1\n\n");
            FntPrint(-1, " %c MODO: %s\n", (cursor_menu == 0) ? '>' : ' ', nomes_modo[modo_jogo]);
            FntPrint(-1, " %c TIME CASA: %s\n", (cursor_menu == 1) ? '>' : ' ', times[sel_time1].nome);
            FntPrint(-1, " %c FORM. CASA: %s\n", (cursor_menu == 2) ? '>' : ' ', formacoes[sel_form1].nome);
            if (modo_jogo != 2) {
                FntPrint(-1, " %c TIME FORA: %s\n", (cursor_menu == 3) ? '>' : ' ', times[sel_time2].nome);
                FntPrint(-1, " %c FORM. FORA: %s\n", (cursor_menu == 4) ? '>' : ' ', formacoes[sel_form2].nome);
            } else FntPrint(-1, " TIME FORA: (SORTEIO TORNEIO)\n FORM. FORA: (SORTEIO TORNEIO)\n");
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
                if (cursor_menu == 4 && modo_jogo != 2) sel_form2 = (sel_form2 + dir + 6) % 6;
                if (cursor_menu == 5) sel_tempo = (sel_tempo + dir + 4) % 4;
                if (cursor_menu == 6) sel_clima_menu = (sel_clima_menu + dir + 6) % 6;
                play_sfx(1);
            }
            if (p1 & (PAD_CROSS | PAD_START)) {
                if (cursor_menu == 7) estado = 4;
                else if (cursor_menu == 8) { if (modo_jogo == 2) iniciar_torneio(); else iniciar_partida(); }
            }
            if (p1 & PAD_TRIANGLE) estado = 4;
        } else if (estado == 4) {
            draw_mapa_controles(); if (p1 & (PAD_TRIANGLE | PAD_CROSS | PAD_START)) estado = 0;
        } else if (estado == 5) {
            const char* nomes_fases[3] = {"QUARTAS DE FINAL", "SEMIFINAL", "GRANDE FINAL"};
            draw_rect(0, 0, SCREEN_X, SCREEN_Y, 15, 30, 50, 15);
            draw_escudo(65, 85, sel_time1, 5); draw_escudo(235, 85, sel_time2, 5);
            FntPrint(-1, "\n COPA DOS CAMPEOES - MATA-MATA\n\n FASE: %s\n\n\n\n\n %s VS %s\n\n\n APERTE X PARA JOGAR", nomes_fases[fase_torneio], times[sel_time1].nome, times[sel_time2].nome);
            if (p1 & (PAD_CROSS | PAD_START)) iniciar_partida();
        } else if (estado == 1) {
            update_ambient_music(frame_count);
            if (!em_penaltis && --frames_restantes <= 0) {
                play_sfx(2);
                if (placar1 == placar2) { em_penaltis = 1; pen_placar1 = 0; pen_placar2 = 0; pen_cobrancas1 = 0; pen_cobrancas2 = 0; reset_bola_turno(1); }
                else estado = 3;
            }
            if (sel_clima_menu == 0 && (frame_count % 900 == 0)) aplicar_clima((rand() % 5) + 1);
            int vento_permitido = 1;
            if (tempos_opcoes[sel_tempo] == 10) { int s = frames_restantes / 60; vento_permitido = ((s > 420) || (s <= 300 && s > 120)); }
            if (clima_atual == 5) {
                if (!vento_permitido || em_penaltis) { vento_vx = 0; vento_vy = 0; }
                else if ((frame_count % 1800 == 0) || (vento_vx == 0 && vento_vy == 0)) sortear_vento();
            }
            if (clima_atual == 1) draw_rect(0, 24, SCREEN_X, SCREEN_Y - 24, 25, 120, 40, 15);
            else if (clima_atual == 2) draw_rect(0, 24, SCREEN_X, SCREEN_Y - 24, 10, 45, 22, 15);
            else if (clima_atual == 3) draw_rect(0, 24, SCREEN_X, SCREEN_Y - 24, 18, 70, 35, 15);
            else if (clima_atual == 4) draw_rect(0, 24, SCREEN_X, SCREEN_Y - 24, 160, 185, 175, 15);
            else draw_rect(0, 24, SCREEN_X, SCREEN_Y - 24, 30, 110, 45, 15);
            if (clima_atual >= 3) {
                for (int i = 0; i < 24; i++) {
                    if (clima_atual == 3) { part_y[i] = (part_y[i] + 5) % SCREEN_Y; part_x[i] = (part_x[i] + 1) % SCREEN_X; draw_rect(part_x[i], part_y[i], 1, 5, 120, 180, 255, 2); }
                    else if (clima_atual == 4) { part_y[i] = (part_y[i] + 1) % SCREEN_Y; part_x[i] = (part_x[i] + ((frame_count + i) % 3 - 1) + SCREEN_X) % SCREEN_X; draw_rect(part_x[i], part_y[i], 2, 2, 255, 255, 255, 2); }
                    else if (clima_atual == 5 && (vento_vx != 0 || vento_vy != 0)) { part_x[i] = (part_x[i] + vento_vx + SCREEN_X) % SCREEN_X; part_y[i] = (part_y[i] + vento_vy + SCREEN_Y) % SCREEN_Y; draw_rect(part_x[i], part_y[i], 6, 1, 210, 240, 210, 2); }
                }
            }
            draw_rect(0, 0, SCREEN_X, 24, 10, 10, 15, 14); draw_escudo(8, 2, sel_time1, 2); draw_escudo(SCREEN_X - 24, 2, sel_time2, 2);
            if (!em_penaltis) FntPrint(-1, " %s %d X %d %s %02d:%02d\n %s | GOL:%d/3 | L1/R1:PASSE", times[sel_time1].nome, placar1, placar2, times[sel_time2].nome, (frames_restantes / 60) / 60, (frames_restantes / 60) % 60, nomes_clima[clima_atual], movs_goleiro);
            else FntPrint(-1, " PENALTIS: %s (%d) X (%d) %s\n COBRANCAS: %d/5 | GOL MOV: %d/3", times[sel_time1].nome, pen_placar1, pen_placar2, times[sel_time2].nome, pen_cobrancas1, movs_goleiro);
            draw_rect(10, 26, SCREEN_X - 20, 2, 255, 255, 255, 13); draw_rect(10, 232, SCREEN_X - 20, 2, 255, 255, 255, 13);
            draw_rect(10, 26, 2, 206, 255, 255, 255, 13); draw_rect(SCREEN_X - 12, 26, 2, 206, 255, 255, 255, 13);
            draw_rect(SCREEN_X / 2, 26, 2, 206, 255, 255, 255, 13);
            draw_rect(5, 85, 5, 85, 230, 230, 230, 12); draw_rect(SCREEN_X - 10, 85, 5, 85, 230, 230, 230, 12);
            int bx = bola_x10 / 10, by = bola_y10 / 10, modo_2p = (modo_jogo == 1);
            if (!bola_em_movimento) {
                if (turno == 1) {
                    if (!em_penaltis) {
                        if (p1 & PAD_R1) { batedor_idx = (batedor_idx + 1) % 4; posicionar_bola_no_batedor(); play_sfx(1); }
                        if (p1 & PAD_L1) { batedor_idx = (batedor_idx + 3) % 4; posicionar_bola_no_batedor(); play_sfx(1); }
                    }
                    bx = bola_x10 / 10; by = bola_y10 / 10;
                    if ((p1 & PAD_UP) && mira_angulo > -3) mira_angulo--;
                    if ((p1 & PAD_DOWN) && mira_angulo < 3) mira_angulo++;
                    if (!em_penaltis) draw_setas_mira(bx, by, 1, mira_angulo);
                    if (modo_2p && movs_goleiro < 3) {
                        if ((p2 & PAD_UP) && gol2_y > 85) { gol2_y -= 14; movs_goleiro++; }
                        if ((p2 & PAD_DOWN) && gol2_y < 132) { gol2_y += 14; movs_goleiro++; }
                    } else if (!modo_2p && movs_goleiro < 3 && (frame_count % 30 == 0) && (rand() % 2 == 0)) {
                        gol2_y += (rand() % 2 == 0) ? 14 : -14; if (gol2_y < 85) gol2_y = 85; if (gol2_y > 132) gol2_y = 132; movs_goleiro++;
                    }
                    if (p1 & PAD_CROSS) { bola_vx10 = (clima_atual == 3) ? 52 : (clima_atual == 4) ? 32 : 42; bola_vy10 = mira_angulo * 16; bola_em_movimento = 1; play_sfx(1); }
                } else {
                    if (movs_goleiro < 3) {
                        if ((p1 & PAD_UP) && gol1_y > 85) { gol1_y -= 14; movs_goleiro++; }
                        if ((p1 & PAD_DOWN) && gol1_y < 132) { gol1_y += 14; movs_goleiro++; }
                    }
                    if (modo_2p) {
                        if (!em_penaltis) {
                            if (p2 & PAD_R1) { batedor_idx = (batedor_idx + 1) % 4; posicionar_bola_no_batedor(); play_sfx(1); }
                            if (p2 & PAD_L1) { batedor_idx = (batedor_idx + 3) % 4; posicionar_bola_no_batedor(); play_sfx(1); }
                        }
                        bx = bola_x10 / 10; by = bola_y10 / 10;
                        if ((p2 & PAD_UP) && mira_angulo > -3) mira_angulo--;
                        if ((p2 & PAD_DOWN) && mira_angulo < 3) mira_angulo++;
                        if (!em_penaltis) draw_setas_mira(bx, by, -1, mira_angulo);
                        if (p2 & PAD_CROSS) { bola_vx10 = (clima_atual == 3) ? -52 : (clima_atual == 4) ? -32 : -42; bola_vy10 = mira_angulo * 16; bola_em_movimento = 1; play_sfx(1); }
                    } else {
                        if (!em_penaltis && (frame_count % 95 == 1)) { batedor_idx = rand() % 4; posicionar_bola_no_batedor(); }
                        bx = bola_x10 / 10; by = bola_y10 / 10;
                        if (!em_penaltis) draw_setas_mira(bx, by, -1, mira_angulo);
                        if (frame_count % 45 == 0) mira_angulo = (rand() % 7) - 3;
                        if (frame_count % 95 == 0) { bola_vx10 = (clima_atual == 3) ? -52 : (clima_atual == 4) ? -32 : -42; bola_vy10 = mira_angulo * 16; bola_em_movimento = 1; play_sfx(1); }
                    }
                }
            }
            else {
                if (clima_atual == 5 && !em_penaltis) { bola_vx10 += (vento_vx / 2); bola_vy10 += (vento_vy / 2); }
                bola_x10 += bola_vx10; bola_y10 += bola_vy10; bx = bola_x10 / 10; by = bola_y10 / 10;
                if (by <= 28 || by >= 226) { bola_vy10 = -bola_vy10; play_sfx(1); }
                int defendeu = 0;
                if (bx <= 21 && by >= gol1_y && by <= gol1_y + GOL_H) defendeu = 1;
                if (bx >= SCREEN_X - 25 && by >= gol2_y && by <= gol2_y + GOL_H) defendeu = 2;
                if (defendeu) {
                    play_sfx(1);
                    if (em_penaltis) {
                        if (turno == 1) pen_cobrancas1++; else pen_cobrancas2++;
                        if (pen_cobrancas1 >= 5 && pen_cobrancas2 == pen_cobrancas1 && pen_placar1 != pen_placar2) estado = 3;
                        else reset_bola_turno((turno == 1) ? 2 : 1);
                    } else reset_bola_turno(defendeu);
                }
                if (!em_penaltis) {
                    for (int i = 0; i < 4; i++) {
                        int p1x = 15 + formacoes[sel_form1].x[i], p1y = formacoes[sel_form1].y[i];
                        int p2x = SCREEN_X - 15 - formacoes[sel_form2].x[i], p2y = formacoes[sel_form2].y[i];
                        if (turno == 2 && abs(bx - p1x) < 8 && abs(by - p1y) < 8) { play_sfx(1); reset_bola_turno(1); }
                        if (turno == 1 && abs(bx - p2x) < 8 && abs(by - p2y) < 8) { play_sfx(1); reset_bola_turno(2); }
                    }
                }
                if (bx <= 10 || bx >= SCREEN_X - 14) {
                    int foi_gol = (by >= 85 && by <= 170), atacou = (bx >= SCREEN_X - 14) ? 1 : 2;
                    if (em_penaltis) {
                        if (atacou == 1) { pen_cobrancas1++; if (foi_gol) pen_placar1++; } else { pen_cobrancas2++; if (foi_gol) pen_placar2++; }
                        if (foi_gol) { play_sfx(3); play_sfx(2); } else play_sfx(1);
                        if (pen_cobrancas1 >= 5 && pen_cobrancas2 == pen_cobrancas1 && pen_placar1 != pen_placar2) estado = 3;
                        else reset_bola_turno((atacou == 1) ? 2 : 1);
                    } else if (foi_gol) {
                        if (atacou == 1) placar1++; else placar2++;
                        ultimo_marcador = atacou; tipo_comemoracao = rand() % 2; timer_evento = 150;
                        play_sfx(3); play_sfx(2); estado = 2;
                    } else reset_bola_turno((atacou == 1) ? 2 : 1);
                }
            }
            draw_rect(13, gol1_y, GOL_W, GOL_H, times[sel_time1].r1, times[sel_time1].g1, times[sel_time1].b1, 5);
            draw_rect(15, gol1_y + 2, GOL_W - 4, GOL_H - 4, times[sel_time1].r2, times[sel_time1].g2, times[sel_time1].b2, 4);
            draw_rect(SCREEN_X - 21, gol2_y, GOL_W, GOL_H, times[sel_time2].r1, times[sel_time2].g1, times[sel_time2].b1, 5);
            draw_rect(SCREEN_X - 19, gol2_y + 2, GOL_W - 4, GOL_H - 4, times[sel_time2].r2, times[sel_time2].g2, times[sel_time2].b2, 4);
            if (!em_penaltis) {
                for (int i = 0; i < 4; i++) {
                    int p1x = 15 + formacoes[sel_form1].x[i], p1y = formacoes[sel_form1].y[i];
                    int p2x = SCREEN_X - 15 - formacoes[sel_form2].x[i], p2y = formacoes[sel_form2].y[i];
                    if (!bola_em_movimento && turno == 1 && batedor_idx == i) draw_rect(p1x - 2, p1y - 2, 11, 11, 255, 240, 0, 6);
                    if (!bola_em_movimento && turno == 2 && batedor_idx == i) draw_rect(p2x - 2, p2y - 2, 11, 11, 255, 240, 0, 6);
                    draw_rect(p1x, p1y, 7, 7, times[sel_time1].r1, times[sel_time1].g1, times[sel_time1].b1, 5);
                    draw_rect(p2x, p2y, 7, 7, times[sel_time2].r1, times[sel_time2].g1, times[sel_time2].b1, 5);
                }
            }
            draw_rect(bx, by, 5, 5, 255, 255, 255, 3);
        } else if (estado == 2) {
            timer_evento--; int tm_gol = (ultimo_marcador == 1) ? sel_time1 : sel_time2;
            draw_rect(30, 50, 260, 140, times[tm_gol].r1, times[tm_gol].g1, times[tm_gol].b1, 14);
            draw_rect(34, 54, 252, 132, 15, 20, 25, 13); draw_escudo(152, 70, tm_gol, 4);
            if (tipo_comemoracao == 0) {
                int pulo = ((frame_count / 8) % 2) * 10;
                for (int i = 0; i < 5; i++) draw_rect(85 + i * 35, 135 - pulo, 10, 10, times[tm_gol].r1, times[tm_gol].g1, times[tm_gol].b1, 3);
                draw_rect(60 + (frame_count * 7) % 200, 60 + (frame_count * 5) % 40, 4, 4, 255, 230, 0, 2);
                FntPrint(-1, "\n\n\n\n\n\n GOOOOL DO %s!\n FESTA NA ARQUIBANCADA!", times[tm_gol].nome);
            } else {
                int slide_x = 60 + ((150 - timer_evento) * 2) % 180;
                draw_rect(slide_x, 140, 14, 6, times[tm_gol].r1, times[tm_gol].g1, times[tm_gol].b1, 3);
                draw_rect(slide_x - 12, 142, 10, 3, 255, 255, 255, 4);
                FntPrint(-1, "\n\n\n\n\n\n GOLACO DE %s!\n CARRINHO NO GRAMADO!", times[tm_gol].nome);
            }
            if (timer_evento <= 0) { reset_bola_turno((ultimo_marcador == 1) ? 2 : 1); estado = 1; }
        } else if (estado == 3) {
            draw_rect(20, 30, 280, 180, 15, 25, 40, 14); FntPrint(-1, "\n\n FIM DE PARTIDA!\n\n");
            if (!em_penaltis) FntPrint(-1, " %s %d X %d %s\n", times[sel_time1].nome, placar1, placar2, times[sel_time2].nome);
            else FntPrint(-1, " %s %d(%d) X (%d)%d %s\n", times[sel_time1].nome, placar1, pen_placar1, pen_placar2, placar2, times[sel_time2].nome);
            int venceu1 = (!em_penaltis) ? (placar1 > placar2) : (pen_placar1 > pen_placar2);
            int campeao = venceu1 ? sel_time1 : sel_time2;
            if (modo_jogo == 2 && venceu1 && fase_torneio < 2) {
                draw_escudo(152, 95, sel_time1, 4);
                FntPrint(-1, "\n\n\n\n %s CLASSIFICADO!\n\n APERTE X PARA PROXIMA FASE", times[sel_time1].nome);
                if (p1 & (PAD_CROSS | PAD_START)) { fase_torneio++; sel_time2 = rivais_torneio[fase_torneio]; sel_form2 = rand() % 6; estado = 5; }
            } else if (modo_jogo == 2 && !venceu1) {
                FntPrint(-1, "\n\n VOCE FOI ELIMINADO DO TORNEIO!\n\n APERTE START PARA O MENU");
                if (p1 & PAD_START) estado = 0;
            } else {
                draw_escudo(152, 95, campeao, 4);
                int brilho = ((frame_count / 10) % 2) * 40;
                draw_rect(154, 122, 12, 10, 255, 215 + brilho / 2, 0, 3); draw_rect(158, 132, 4, 6, 255, 215, 0, 3); draw_rect(152, 138, 16, 4, 200, 150, 0, 3);
                for (int c = 0; c < 12; c++) draw_rect(40 + (c * 21), 40 + ((frame_count * 2 + c * 17) % 150), 3, 3, times[campeao].r1, times[campeao].g1, times[campeao].b1, 2);
                FntPrint(-1, "\n\n\n\n\n CAMPEAO: %s!\n APERTE START PARA VOLTAR", times[campeao].nome);
                if (p1 & PAD_START) estado = 0;
            }
        }
        FntFlush(-1); DrawSync(0); VSync(0); PutDispEnv(&disp[db]); PutDrawEnv(&draw[db]); SetDispMask(1); DrawOTag(ot[db] + 15); db = !db;
    }
    return 0;
}
