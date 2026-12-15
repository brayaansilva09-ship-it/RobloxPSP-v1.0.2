/*
 * ROBLOX Xbox One (2019 Edition) - PSP Homebrew Source (PSPSDK / GU)
 * Controles:
 *   Analogico: Movimentacao 360 graus (X/Y)
 *   D-Pad: Navegar no dashboard / ajustar camera
 *   X (Cross): Pular / Selecionar / Press Any Button
 *   O (Circle): Voltar / Pausar
 *   Triangulo: Trocar camera / Modo
 *   Quadrado: Resetar personagem ("Oof!")
 *   Start: Menu rapido / Pausar
 */

#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspgu.h>
#include <pspgum.h>
#include <psprtc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

PSP_MODULE_INFO("ROBLOX2019", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#define BUF_WIDTH 512
#define SCR_WIDTH 480
#define SCR_HEIGHT 272

static unsigned int __attribute__((aligned(16))) dlist[262144];

typedef struct {
    float x, y, z;
    unsigned int color;
} Vertex;

typedef enum {
    SCREEN_SPLASH = 0,
    SCREEN_DASHBOARD = 1,
    SCREEN_INGAME = 2
} ScreenState;

typedef enum {
    GAME_NDS = 0,
    GAME_BOXMAP = 1,
    GAME_OBBY = 2,
    GAME_SPEEDRUN = 3
} GameMode;

typedef struct {
    float x, y, z;
    float vx, vy, vz;
    float yaw;
    int grounded;
    int alive;
    float respawnTimer;
    unsigned int headColor;
    unsigned int torsoColor;
    unsigned int legColor;
    char name[20];
    int isBot;
    float aiTimer;
    float aiDirX, aiDirZ;
    int aiJumpCooldown;
} Player;

static ScreenState screen = SCREEN_SPLASH;
static GameMode currentGame = GAME_NDS;
static int dashTab = 0;       // 0=Home, 1=Avatar, 2=Games, 3=Friends, 4=Robux
static int dashSelection = 0; // 0..3 jogos
static int avatarPreset = 0;  // 0=Classic Noob, 1=Red/Blue, 2=Dark Ninja, 3=Cyan/White
static int robux = 1337;
static int wins = 0;
static float worldTime = 0.0f;
static float camYaw = 0.65f;
static float camPitch = 0.35f;
static float camDist = 9.0f;
static int disasterType = 0; // 0=Meteor, 1=Tsunami, 2=Tornado, 3=Acid Rain
static float disasterTimer = 14.0f;
static float tsunamiZ = -35.0f;
static char chatMsg[64] = "Bem-vindo ao ROBLOX Xbox One (2019)!";

#define MAX_PLAYERS 7
static Player players[MAX_PLAYERS];

static unsigned int makeColor(int r, int g, int b, int a) {
    return (a << 24) | (b << 16) | (g << 8) | r;
}

static void applyAvatarPreset(Player *p, int preset) {
    if (preset == 0) {
        p->headColor  = makeColor(255, 224, 55, 255);
        p->torsoColor = makeColor(13, 105, 172, 255);
        p->legColor   = makeColor(164, 189, 71, 255);
    } else if (preset == 1) {
        p->headColor  = makeColor(245, 205, 48, 255);
        p->torsoColor = makeColor(210, 40, 40, 255);
        p->legColor   = makeColor(35, 80, 210, 255);
    } else if (preset == 2) {
        p->headColor  = makeColor(45, 45, 52, 255);
        p->torsoColor = makeColor(28, 28, 34, 255);
        p->legColor   = makeColor(20, 20, 24, 255);
    } else {
        p->headColor  = makeColor(255, 224, 55, 255);
        p->torsoColor = makeColor(0, 200, 220, 255);
        p->legColor   = makeColor(235, 240, 245, 255);
    }
}

static void initPlayers(void) {
    const char *botNames[6] = {"Guest_1337", "Builderman", "xX_Noob_Xx", "Robloxian99", "TixHunter", "BaconHair"};
    for (int i = 0; i < MAX_PLAYERS; i++) {
        memset(&players[i], 0, sizeof(Player));
        players[i].alive = 1;
        players[i].x = (i - 3) * 2.2f;
        players[i].y = 3.0f;
        players[i].z = (i == 0) ? 4.0f : -2.0f;
        if (i == 0) {
            snprintf(players[i].name, sizeof(players[i].name), "DaWizardBoi");
            players[i].isBot = 0;
            applyAvatarPreset(&players[i], avatarPreset);
        } else {
            snprintf(players[i].name, sizeof(players[i].name), "%s", botNames[i - 1]);
            players[i].isBot = 1;
            applyAvatarPreset(&players[i], i % 4);
        }
    }
}

static void killPlayer(Player *p) {
    if (!p->alive) return;
    p->alive = 0;
    p->respawnTimer = 2.5f;
    p->vy = 6.5f;
    if (!p->isBot) {
        snprintf(chatMsg, sizeof(chatMsg), "Oof! %s foi resetado.", p->name);
    }
}

static void drawBox(float cx, float cy, float cz, float sx, float sy, float sz, unsigned int color) {
    float hx = sx * 0.5f, hy = sy * 0.5f, hz = sz * 0.5f;
    Vertex *v = (Vertex *)sceGuGetMemory(36 * sizeof(Vertex));
    if (!v) return;

    float p[8][3] = {
        {cx - hx, cy - hy, cz + hz}, {cx + hx, cy - hy, cz + hz},
        {cx + hx, cy + hy, cz + hz}, {cx - hx, cy + hy, cz + hz},
        {cx - hx, cy - hy, cz - hz}, {cx + hx, cy - hy, cz - hz},
        {cx + hx, cy + hy, cz - hz}, {cx - hx, cy + hy, cz - hz}
    };

    int idx[36] = {
        0,1,2, 0,2,3, // front
        5,4,7, 5,7,6, // back
        4,0,3, 4,3,7, // left
        1,5,6, 1,6,2, // right
        3,2,6, 3,6,7, // top
        4,5,1, 4,1,0  // bottom
    };

    for (int i = 0; i < 36; i++) {
        unsigned int c = color;
        if (i >= 24 && i < 30) {
            // leve destaque no topo estilo stud/superficie
            int r = (c & 0xff);
            int g = ((c >> 8) & 0xff);
            int b = ((c >> 16) & 0xff);
            r = r + 24 > 255 ? 255 : r + 24;
            g = g + 24 > 255 ? 255 : g + 24;
            b = b + 24 > 255 ? 255 : b + 24;
            c = makeColor(r, g, b, 255);
        } else if (i >= 30) {
            int r = ((c & 0xff) * 7) / 10;
            int g = (((c >> 8) & 0xff) * 7) / 10;
            int b = (((c >> 16) & 0xff) * 7) / 10;
            c = makeColor(r, g, b, 255);
        }
        v[i].x = p[idx[i]][0];
        v[i].y = p[idx[i]][1];
        v[i].z = p[idx[i]][2];
        v[i].color = c;
    }
    sceGuDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 36, 0, v);
}

static void drawR6Avatar(Player *p, float t) {
    float walk = sinf(t * 10.0f) * 0.45f * (fabsf(p->vx) + fabsf(p->vz) > 0.2f ? 1.0f : 0.0f);
    float tilt = p->alive ? 0.0f : t * 8.0f;

    sceGumPushMatrix();
    sceGumTranslate((ScePspFVector3[]){p->x, p->y + 1.5f, p->z});
    sceGumRotateZ(p->alive ? 0.0f : tilt);
    sceGumRotateY(p->yaw);

    // Torso (2x2x1)
    drawBox(0.0f, 0.0f, 0.0f, 1.3f, 1.3f, 0.7f, p->torsoColor);
    // Cabeca (1.2x1.2x1.2)
    drawBox(0.0f, 1.25f, 0.0f, 0.9f, 0.9f, 0.9f, p->headColor);
    // Olhos e sorriso simples
    drawBox(-0.18f, 1.32f, 0.47f, 0.12f, 0.22f, 0.06f, makeColor(20, 20, 20, 255));
    drawBox( 0.18f, 1.32f, 0.47f, 0.12f, 0.22f, 0.06f, makeColor(20, 20, 20, 255));
    drawBox( 0.0f,  1.12f, 0.47f, 0.36f, 0.09f, 0.06f, makeColor(20, 20, 20, 255));

    // Braco Esquerdo / Direito
    drawBox(-1.0f, walk * 0.5f, -walk * 0.5f, 0.65f, 1.3f, 0.65f, p->headColor);
    drawBox( 1.0f, -walk * 0.5f, walk * 0.5f, 0.65f, 1.3f, 0.65f, p->headColor);

    // Perna Esquerda / Direita
    drawBox(-0.35f, -1.3f, walk * 0.6f, 0.65f, 1.3f, 0.65f, p->legColor);
    drawBox( 0.35f, -1.3f, -walk * 0.6f, 0.65f, 1.3f, 0.65f, p->legColor);

    sceGumPopMatrix();
}

static float getFloorHeightAt(float x, float z) {
    if (currentGame == GAME_NDS) {
        if (fabsf(x) < 16.0f && fabsf(z) < 16.0f) return 0.0f;
        // Torre central
        if (fabsf(x) < 4.5f && fabsf(z) < 4.5f) return 4.5f;
    } else if (currentGame == GAME_BOXMAP) {
        if (fabsf(x) < 22.0f && fabsf(z) < 22.0f) return 0.0f;
    } else if (currentGame == GAME_OBBY || currentGame == GAME_SPEEDRUN) {
        for (int i = 0; i < 8; i++) {
            float px = 0.0f;
            float py = i * 1.1f;
            float pz = -i * 6.5f;
            if (fabsf(x - px) < 3.2f && fabsf(z - pz) < 3.2f) {
                return py + 0.5f;
            }
        }
    }
    return -999.0f;
}

static void updateSimulation(float dt) {
    worldTime += dt;

    if (screen == SCREEN_SPLASH) {
        camYaw += dt * 0.18f;
        return;
    }

    if (screen != SCREEN_INGAME) return;

    if (currentGame == GAME_NDS) {
        disasterTimer -= dt;
        if (disasterTimer <= 0.0f) {
            disasterType = (disasterType + 1) % 4;
            disasterTimer = 14.0f;
            tsunamiZ = -35.0f;
            const char *dNames[4] = {"CHUVA DE METEOROS!", "TSUNAMI GIGANTE!", "TORNADO!", "CHUVA ACIDA!"};
            snprintf(chatMsg, sizeof(chatMsg), "Alerta: %s Corra para a torre!", dNames[disasterType]);
        }
        if (disasterType == 1) {
            tsunamiZ += dt * 9.0f;
        }
    }

    for (int i = 0; i < MAX_PLAYERS; i++) {
        Player *p = &players[i];
        if (!p->alive) {
            p->respawnTimer -= dt;
            p->y += p->vy * dt;
            p->vy -= 18.0f * dt;
            if (p->respawnTimer <= 0.0f) {
                p->alive = 1;
                p->x = (i - 3) * 1.8f;
                p->y = 4.0f;
                p->z = (currentGame == GAME_OBBY || currentGame == GAME_SPEEDRUN) ? 0.0f : 3.0f;
                p->vx = p->vy = p->vz = 0.0f;
            }
            continue;
        }

        if (p->isBot) {
            p->aiTimer -= dt;
            if (p->aiTimer <= 0.0f) {
                p->aiTimer = 1.2f + (float)(rand() % 15) * 0.1f;
                if (currentGame == GAME_OBBY || currentGame == GAME_SPEEDRUN) {
                    p->aiDirX = ((float)(rand() % 10) - 5.0f) * 0.08f;
                    p->aiDirZ = -0.85f;
                } else if (currentGame == GAME_NDS && disasterType == 1) {
                    // Fugir do tsunami para +Z e torre
                    p->aiDirX = ((float)(rand() % 10) - 5.0f) * 0.12f;
                    p->aiDirZ = 0.85f;
                } else {
                    float ang = ((float)(rand() % 360)) * 0.01745f;
                    p->aiDirX = cosf(ang) * 0.7f;
                    p->aiDirZ = sinf(ang) * 0.7f;
                }
            }
            float spd = (currentGame == GAME_SPEEDRUN) ? 9.5f : 6.2f;
            p->vx = p->aiDirX * spd;
            p->vz = p->aiDirZ * spd;
            if (fabsf(p->vx) + fabsf(p->vz) > 0.1f) {
                p->yaw = atan2f(-p->vx, -p->vz);
            }
            if (p->grounded && (rand() % 45 == 0)) {
                p->vy = 8.5f;
                p->grounded = 0;
            }
        }

        p->x += p->vx * dt;
        p->z += p->vz * dt;
        p->vy -= 22.0f * dt;
        p->y += p->vy * dt;

        float floorY = getFloorHeightAt(p->x, p->z);
        if (p->y <= floorY + 1.5f && p->vy <= 0.0f) {
            p->y = floorY + 1.5f;
            p->vy = 0.0f;
            p->grounded = 1;
        } else if (floorY < -100.0f) {
            p->grounded = 0;
        }

        if (p->y < -16.0f) {
            killPlayer(p);
        }

        if (currentGame == GAME_NDS && disasterType == 1 && p->alive) {
            if (fabsf(p->z - tsunamiZ) < 2.2f && p->y < 5.0f) {
                killPlayer(p);
            }
        }
    }
}

static void drawWorld3D(void) {
    if (screen == SCREEN_SPLASH) {
        sceGuClearColor(makeColor(24, 30, 38, 255));
    } else if (screen == SCREEN_DASHBOARD) {
        sceGuClearColor(makeColor(15, 25, 36, 255));
    } else {
        if (currentGame == GAME_SPEEDRUN) {
            sceGuClearColor(makeColor(12, 14, 24, 255));
        } else {
            sceGuClearColor(makeColor(78, 158, 240, 255));
        }
    }
    sceGuClearDepth(0xffff);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);

    sceGumMatrixMode(GU_PROJECTION);
    sceGumLoadIdentity();
    sceGumPerspective(65.0f, (float)SCR_WIDTH / (float)SCR_HEIGHT, 0.2f, 140.0f);

    sceGumMatrixMode(GU_VIEW);
    sceGumLoadIdentity();

    if (screen == SCREEN_SPLASH) {
        float ex = cosf(camYaw) * 18.0f;
        float ez = sinf(camYaw) * 18.0f;
        sceGumLookAt(
            (ScePspFVector3[]){ex, 10.0f, ez},
            (ScePspFVector3[]){0.0f, 3.0f, 0.0f},
            (ScePspFVector3[]){0.0f, 1.0f, 0.0f}
        );
        // Cidade minimalista monocromatica (Foto 2)
        drawBox(0.0f, 0.0f, 0.0f, 24.0f, 1.0f, 24.0f, makeColor(120, 128, 136, 255));
        drawBox(-6.0f, 5.0f, -4.0f, 3.5f, 10.0f, 3.5f, makeColor(165, 172, 180, 255));
        drawBox( 5.0f, 7.5f, -5.0f, 4.0f, 15.0f, 4.0f, makeColor(145, 152, 160, 255));
        drawBox( 0.0f, 11.0f, 2.0f, 2.2f, 22.0f, 2.2f, makeColor(190, 196, 202, 255));
        return;
    }

    if (screen == SCREEN_DASHBOARD) {
        sceGumLookAt(
            (ScePspFVector3[]){0.0f, 3.8f, 6.2f},
            (ScePspFVector3[]){0.0f, 2.6f, 0.0f},
            (ScePspFVector3[]){0.0f, 1.0f, 0.0f}
        );
        drawR6Avatar(&players[0], worldTime);
        return;
    }

    Player *me = &players[0];
    float eyeX = me->x + sinf(camYaw) * cosf(camPitch) * camDist;
    float eyeY = me->y + 1.5f + sinf(camPitch) * camDist;
    float eyeZ = me->z + cosf(camYaw) * cosf(camPitch) * camDist;

    sceGumLookAt(
        (ScePspFVector3[]){eyeX, eyeY, eyeZ},
        (ScePspFVector3[]){me->x, me->y + 1.5f, me->z},
        (ScePspFVector3[]){0.0f, 1.0f, 0.0f}
    );

    if (currentGame == GAME_NDS) {
        // Ilha classica com studs/grama e terra
        drawBox(0.0f, -0.5f, 0.0f, 32.0f, 1.0f, 32.0f, makeColor(75, 168, 62, 255));
        drawBox(0.0f, -2.5f, 0.0f, 28.0f, 3.0f, 28.0f, makeColor(122, 82, 48, 255));
        // Torre central de 3 andares
        drawBox(0.0f, 2.2f, 0.0f, 9.0f, 4.4f, 9.0f, makeColor(175, 180, 188, 255));
        drawBox(0.0f, 4.6f, 0.0f, 9.6f, 0.6f, 9.6f, makeColor(200, 60, 55, 255));
        // Tsunami gigante quando ativo
        if (disasterType == 1) {
            drawBox(0.0f, 4.5f, tsunamiZ, 34.0f, 9.0f, 2.2f, makeColor(25, 130, 245, 255));
        }
    } else if (currentGame == GAME_BOXMAP) {
        // Mapa nostalgico das caixas gigantes abertas
        drawBox(0.0f, -0.5f, 0.0f, 44.0f, 1.0f, 44.0f, makeColor(90, 175, 75, 255));
        // Caixa Doge (Amarela)
        drawBox(-9.0f, 3.0f, -6.0f, 8.0f, 6.0f, 8.0f, makeColor(245, 215, 65, 255));
        // Caixa Minion (Azul/Amarelo)
        drawBox( 9.0f, 3.0f, -6.0f, 8.0f, 6.0f, 8.0f, makeColor(55, 125, 225, 255));
        // Caixa Nyan / Vermelha
        drawBox( 0.0f, 3.5f, -12.0f, 9.0f, 7.0f, 7.0f, makeColor(225, 65, 85, 255));
    } else if (currentGame == GAME_OBBY || currentGame == GAME_SPEEDRUN) {
        unsigned int rainbow[8] = {
            makeColor(235, 50, 50, 255),
            makeColor(245, 140, 35, 255),
            makeColor(245, 225, 45, 255),
            makeColor(65, 205, 75, 255),
            makeColor(45, 175, 245, 255),
            makeColor(65, 85, 235, 255),
            makeColor(155, 65, 235, 255),
            makeColor(235, 70, 175, 255)
        };
        for (int i = 0; i < 8; i++) {
            float py = i * 1.1f;
            float pz = -i * 6.5f;
            drawBox(0.0f, py, pz, 6.4f, 1.0f, 6.4f, rainbow[i]);
        }
    }

    for (int i = 0; i < MAX_PLAYERS; i++) {
        drawR6Avatar(&players[i], worldTime);
    }
}

/* Desenho 2D simples direto no framebuffer de 32-bit para HUD estilo Xbox One 2019 */
static unsigned int *getFrameBufferPtr(void) {
    void *fb = sceGeEdramGetAddr();
    int drawBuf = (sceDisplayGetCurrentFrameBuf() == fb) ? 1 : 0;
    return (unsigned int *)((char *)fb + (drawBuf ? BUF_WIDTH * SCR_HEIGHT * 4 : 0));
}

static void drawRect2D(int x, int y, int w, int h, unsigned int color) {
    unsigned int *vram = getFrameBufferPtr();
    if (!vram) return;
    for (int j = y; j < y + h; j++) {
        if (j < 0 || j >= SCR_HEIGHT) continue;
        for (int i = x; i < x + w; i++) {
            if (i < 0 || i >= SCR_WIDTH) continue;
            vram[j * BUF_WIDTH + i] = color;
        }
    }
}

/* Fonte bitmap 5x7 compacta */
static const unsigned char font5x7[96][5] = {
    {0x00,0x00,0x00,0x00,0x00}, // 32 ' '
    {0x00,0x00,0x5F,0x00,0x00}, // 33 '!'
    {0x00,0x07,0x00,0x07,0x00}, // 34 '"'
    {0x14,0x7F,0x14,0x7F,0x14}, // 35 '#'
    {0x24,0x2A,0x7F,0x2A,0x12}, // 36 '$'
    {0x23,0x13,0x08,0x64,0x62}, // 37 '%'
    {0x36,0x49,0x55,0x22,0x50}, // 38 '&'
    {0x00,0x05,0x03,0x00,0x00}, // 39 '''
    {0x00,0x1C,0x22,0x41,0x00}, // 40 '('
    {0x00,0x41,0x22,0x1C,0x00}, // 41 ')'
    {0x14,0x08,0x3E,0x08,0x14}, // 42 '*'
    {0x08,0x08,0x3E,0x08,0x08}, // 43 '+'
    {0x00,0x50,0x30,0x00,0x00}, // 44 ','
    {0x08,0x08,0x08,0x08,0x08}, // 45 '-'
    {0x00,0x60,0x60,0x00,0x00}, // 46 '.'
    {0x20,0x10,0x08,0x04,0x02}, // 47 '/'
    {0x3E,0x51,0x49,0x45,0x3E}, // 48 '0'
    {0x00,0x42,0x7F,0x40,0x00}, // 49 '1'
    {0x42,0x61,0x51,0x49,0x46}, // 50 '2'
    {0x21,0x41,0x45,0x4B,0x31}, // 51 '3'
    {0x18,0x14,0x12,0x7F,0x10}, // 52 '4'
    {0x27,0x45,0x45,0x45,0x39}, // 53 '5'
    {0x3C,0x4A,0x49,0x49,0x30}, // 54 '6'
    {0x01,0x71,0x09,0x05,0x03}, // 55 '7'
    {0x36,0x49,0x49,0x49,0x36}, // 56 '8'
    {0x06,0x49,0x49,0x29,0x1E}, // 57 '9'
    {0x00,0x36,0x36,0x00,0x00}, // 58 ':'
    {0x00,0x56,0x36,0x00,0x00}, // 59 ';'
    {0x08,0x14,0x22,0x41,0x00}, // 60 '<'
    {0x14,0x14,0x14,0x14,0x14}, // 61 '='
    {0x00,0x41,0x22,0x14,0x08}, // 62 '>'
    {0x02,0x01,0x51,0x09,0x06}, // 63 '?'
    {0x32,0x49,0x79,0x41,0x3E}, // 64 '@'
    {0x7E,0x11,0x11,0x11,0x7E}, // 65 'A'
    {0x7F,0x49,0x49,0x49,0x36}, // 66 'B'
    {0x3E,0x41,0x41,0x41,0x22}, // 67 'C'
    {0x7F,0x41,0x41,0x22,0x1C}, // 68 'D'
    {0x7F,0x49,0x49,0x49,0x41}, // 69 'E'
    {0x7F,0x09,0x09,0x09,0x01}, // 70 'F'
    {0x3E,0x41,0x49,0x49,0x7A}, // 71 'G'
    {0x7F,0x08,0x08,0x08,0x7F}, // 72 'H'
    {0x00,0x41,0x7F,0x41,0x00}, // 73 'I'
    {0x20,0x40,0x41,0x3F,0x01}, // 74 'J'
    {0x7F,0x08,0x14,0x22,0x41}, // 75 'K'
    {0x7F,0x40,0x40,0x40,0x40}, // 76 'L'
    {0x7F,0x02,0x0C,0x02,0x7F}, // 77 'M'
    {0x7F,0x04,0x08,0x10,0x7F}, // 78 'N'
    {0x3E,0x41,0x41,0x41,0x3E}, // 79 'O'
    {0x7F,0x09,0x09,0x09,0x06}, // 80 'P'
    {0x3E,0x41,0x51,0x21,0x5E}, // 81 'Q'
    {0x7F,0x09,0x19,0x29,0x46}, // 82 'R'
    {0x46,0x49,0x49,0x49,0x31}, // 83 'S'
    {0x01,0x01,0x7F,0x01,0x01}, // 84 'T'
    {0x3F,0x40,0x40,0x40,0x3F}, // 85 'U'
    {0x1F,0x20,0x40,0x20,0x1F}, // 86 'V'
    {0x3F,0x40,0x38,0x40,0x3F}, // 87 'W'
    {0x63,0x14,0x08,0x14,0x63}, // 88 'X'
    {0x07,0x08,0x70,0x08,0x07}, // 89 'Y'
    {0x61,0x51,0x49,0x45,0x43}, // 90 'Z'
    {0x00,0x7F,0x41,0x41,0x00}, // 91 '['
    {0x02,0x04,0x08,0x10,0x20}, // 92 '\'
    {0x00,0x41,0x41,0x7F,0x00}, // 93 ']'
    {0x04,0x02,0x01,0x02,0x04}, // 94 '^'
    {0x40,0x40,0x40,0x40,0x40}, // 95 '_'
};

static void drawChar2D(int x, int y, char c, unsigned int color, int scale) {
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    int idx = (int)c - 32;
    if (idx < 0 || idx >= 96) idx = 0;
    const unsigned char *glyph = font5x7[idx];
    for (int col = 0; col < 5; col++) {
        unsigned char bits = glyph[col];
        for (int row = 0; row < 7; row++) {
            if (bits & (1 << row)) {
                drawRect2D(x + col * scale, y + row * scale, scale, scale, color);
            }
        }
    }
}

static void drawText2D(int x, int y, const char *s, unsigned int color, int scale) {
    int curX = x;
    for (int i = 0; s[i] != ' '; i++) {
        drawChar2D(curX, y, s[i], color, scale);
        curX += 6 * scale;
    }
}

static void drawHUD(void) {
    unsigned int white = makeColor(255, 255, 255, 255);
    unsigned int redLogo = makeColor(225, 38, 38, 255);
    unsigned int panelBg = makeColor(18, 30, 44, 255);
    unsigned int selBorder = makeColor(255, 255, 255, 255);

    if (screen == SCREEN_SPLASH) {
        drawRect2D(130, 88, 220, 44, redLogo);
        drawText2D(156, 98, "R O B L O X", white, 3);
        drawText2D(152, 140, "POWERING IMAGINATION", white, 1);
        drawText2D(142, 186, "PRESS X OR ANY BUTTON TO BEGIN", white, 1);
        return;
    }

    if (screen == SCREEN_DASHBOARD) {
        // Barra superior Xbox One 2019
        drawText2D(18, 14, "ROBLOX", white, 2);
        drawText2D(320, 16, "ACCOUNT: OVER 13 YRS", makeColor(180, 195, 210, 255), 1);

        const char *tabs[5] = {"HOME", "AVATAR", "GAMES", "FRIENDS", "ROBUX"};
        int tx = 18;
        for (int i = 0; i < 5; i++) {
            unsigned int col = (i == dashTab) ? white : makeColor(145, 165, 185, 255);
            drawText2D(tx, 42, tabs[i], col, 2);
            if (i == dashTab) {
                drawRect2D(tx, 60, (int)strlen(tabs[i]) * 12, 3, white);
            }
            tx += (int)strlen(tabs[i]) * 12 + 22;
        }

        // Cartao esquerdo do jogador (Avatar R6)
        drawText2D(18, 76, "DAWIZARDBOI", white, 1);
        drawRect2D(18, 90, 118, 118, panelBg);
        drawRect2D(18, 90, 118, 3, selBorder);
        drawText2D(26, 214, "PRESET: ", makeColor(180, 195, 210, 255), 1);
        drawText2D(74, 214, avatarPreset == 0 ? "NOOB" : (avatarPreset == 1 ? "HERO" : (avatarPreset == 2 ? "NINJA" : "CYBER")), white, 1);

        // Grade de jogos (4 tiles)
        const char *gTitles[4] = {"NATURAL DISASTER", "CAIXAS (BOX MAP)", "MEGA OBBY", "SPEED RUN 4"};
        unsigned int gColors[4] = {
            makeColor(42, 128, 215, 255),
            makeColor(225, 185, 45, 255),
            makeColor(215, 65, 155, 255),
            makeColor(35, 35, 55, 255)
        };
        drawText2D(156, 76, "FEATURED GAMES (X: PLAY | TRIANGLE: AVATAR)", white, 1);

        for (int g = 0; g < 4; g++) {
            int gx = 156 + (g % 2) * 156;
            int gy = 92 + (g / 2) * 76;
            drawRect2D(gx, gy, 146, 66, gColors[g]);
            if (dashSelection == g) {
                drawRect2D(gx - 2, gy - 2, 150, 2, selBorder);
                drawRect2D(gx - 2, gy + 66, 150, 2, selBorder);
                drawRect2D(gx - 2, gy - 2, 2, 70, selBorder);
                drawRect2D(gx + 146, gy - 2, 2, 70, selBorder);
            }
            drawText2D(gx + 8, gy + 28, gTitles[g], white, 1);
        }

        char statsBuf[64];
        snprintf(statsBuf, sizeof(statsBuf), "ROBUX: %d   WINS: %d", robux, wins);
        drawText2D(18, 248, statsBuf, makeColor(120, 235, 140, 255), 1);
        drawText2D(280, 248, "[X] JOGAR   [TRI] SKIN   [O] VOLTAR", white, 1);
        return;
    }

    // HUD In-Game estilo Roblox 2019
    drawRect2D(8, 8, 180, 22, makeColor(15, 20, 28, 255));
    drawText2D(14, 15, chatMsg, white, 1);

    char topRight[64];
    if (currentGame == GAME_NDS) {
        snprintf(topRight, sizeof(topRight), "DESASTRE EM: %.0fs", disasterTimer > 0 ? disasterTimer : 0.0f);
    } else {
        snprintf(topRight, sizeof(topRight), "WINS: %d  R$ %d", wins, robux);
    }
    drawRect2D(310, 8, 162, 20, makeColor(15, 20, 28, 255));
    drawText2D(318, 14, topRight, white, 1);

    drawText2D(14, 252, "ANALOGICO: MOVER  |  X: PULAR  |  QUAD: OOF  |  O: MENU", white, 1);
}

static void setupGU(void) {
    sceGuInit();
    sceGuStart(GU_DIRECT, dlist);
    sceGuDrawBuffer(GU_PSM_8888, (void *)0, BUF_WIDTH);
    sceGuDispBuffer(SCR_WIDTH, SCR_HEIGHT, (void *)(BUF_WIDTH * SCR_HEIGHT * 4), BUF_WIDTH);
    sceGuDepthBuffer((void *)(BUF_WIDTH * SCR_HEIGHT * 8), BUF_WIDTH);
    sceGuOffset(2048 - (SCR_WIDTH / 2), 2048 - (SCR_HEIGHT / 2));
    sceGuViewport(2048, 2048, SCR_WIDTH, SCR_HEIGHT);
    sceGuDepthRange(0xc350, 0x2710);
    sceGuScissor(0, 0, SCR_WIDTH, SCR_HEIGHT);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuDepthFunc(GU_GEQUAL);
    sceGuEnable(GU_DEPTH_TEST);
    sceGuFrontFace(GU_CW);
    sceGuEnable(GU_CULL_FACE);
    sceGuShadeModel(GU_SMOOTH);
    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
}

static int exitCallback(int arg1, int arg2, void *common) {
    sceKernelExitGame();
    return 0;
}

static int callbackThread(SceSize args, void *argp) {
    int cbid = sceKernelCreateCallback("Exit Callback", exitCallback, NULL);
    sceKernelRegisterExitCallback(cbid);
    sceKernelSleepThreadCB();
    return 0;
}

static int setupCallbacks(void) {
    int thid = sceKernelCreateThread("update_thread", callbackThread, 0x11, 0xFA0, 0, 0);
    if (thid >= 0) sceKernelStartThread(thid, 0, 0);
    return thid;
}

int main(void) {
    setupCallbacks();
    setupGU();
    initPlayers();

    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

    SceCtrlData pad, oldPad;
    memset(&oldPad, 0, sizeof(oldPad));

    u64 lastTick = 0;
    sceRtcGetCurrentTick(&lastTick);
    u32 tickRes = sceRtcGetTickResolution();

    while (1) {
        u64 nowTick = 0;
        sceRtcGetCurrentTick(&nowTick);
        float dt = (float)(nowTick - lastTick) / (float)tickRes;
        if (dt > 0.05f) dt = 0.05f;
        if (dt < 0.001f) dt = 0.016f;
        lastTick = nowTick;

        sceCtrlReadBufferPositive(&pad, 1);
        unsigned int pressed = pad.Buttons & ~oldPad.Buttons;

        if (screen == SCREEN_SPLASH) {
            if (pressed || (pad.Lx < 50 || pad.Lx > 205 || pad.Ly < 50 || pad.Ly > 205)) {
                screen = SCREEN_DASHBOARD;
            }
        } else if (screen == SCREEN_DASHBOARD) {
            if (pressed & PSP_CTRL_RIGHT) dashSelection = (dashSelection + 1) % 4;
            if (pressed & PSP_CTRL_LEFT)  dashSelection = (dashSelection + 3) % 4;
            if (pressed & PSP_CTRL_DOWN)  dashSelection = (dashSelection + 2) % 4;
            if (pressed & PSP_CTRL_UP)    dashSelection = (dashSelection + 2) % 4;

            if (pressed & PSP_CTRL_TRIANGLE) {
                avatarPreset = (avatarPreset + 1) % 4;
                applyAvatarPreset(&players[0], avatarPreset);
            }

            if (pressed & PSP_CTRL_CROSS) {
                currentGame = (GameMode)dashSelection;
                screen = SCREEN_INGAME;
                initPlayers();
                snprintf(chatMsg, sizeof(chatMsg), "Entrou no mapa!");
            }

            if (pressed & PSP_CTRL_CIRCLE) {
                screen = SCREEN_SPLASH;
            }
        } else if (screen == SCREEN_INGAME) {
            Player *me = &players[0];
            float ax = ((float)pad.Lx - 128.0f) / 128.0f;
            float ay = ((float)pad.Ly - 128.0f) / 128.0f;
            if (fabsf(ax) < 0.16f) ax = 0.0f;
            if (fabsf(ay) < 0.16f) ay = 0.0f;

            if (pad.Buttons & PSP_CTRL_LEFT)  camYaw -= 2.2f * dt;
            if (pad.Buttons & PSP_CTRL_RIGHT) camYaw += 2.2f * dt;
            if (pad.Buttons & PSP_CTRL_UP)    camPitch += 1.4f * dt;
            if (pad.Buttons & PSP_CTRL_DOWN)  camPitch -= 1.4f * dt;
            if (camPitch < 0.10f) camPitch = 0.10f;
            if (camPitch > 1.15f) camPitch = 1.15f;

            float fwdX = -sinf(camYaw);
            float fwdZ = -cosf(camYaw);
            float rightX = cosf(camYaw);
            float rightZ = -sinf(camYaw);

            float moveX = rightX * ax - fwdX * ay;
            float moveZ = rightZ * ax - fwdZ * ay;
            float spd = (currentGame == GAME_SPEEDRUN) ? 10.5f : 7.0f;

            me->vx = moveX * spd;
            me->vz = moveZ * spd;
            if (fabsf(moveX) + fabsf(moveZ) > 0.05f) {
                me->yaw = atan2f(-moveX, -moveZ);
            }

            if ((pressed & PSP_CTRL_CROSS) && me->grounded && me->alive) {
                me->vy = 9.2f;
                me->grounded = 0;
            }

            if (pressed & PSP_CTRL_SQUARE) {
                killPlayer(me);
            }

            if (pressed & PSP_CTRL_CIRCLE) {
                screen = SCREEN_DASHBOARD;
            }
        }

        updateSimulation(dt);

        sceGuStart(GU_DIRECT, dlist);
        drawWorld3D();
        sceGuFinish();
        sceGuSync(0, 0);

        drawHUD();

        sceDisplayWaitVblankStart();
        sceGuSwapBuffers();

        oldPad = pad;
    }

    return 0;
}
