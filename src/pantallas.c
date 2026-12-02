// Pantallas: idioma, título, menús, historia, cómo jugar, intros de mundo y desenlaces
#include "juego.h"

bool titulo_parpadeo = FALSE;
static const Image* imagen_actual = NULL;
static bool presentar_pendiente = FALSE;

// ------------------------------------------------------------------ utilidades
#define MAX_SPR_PANTALLA 10
static Sprite* spr_pant[MAX_SPR_PANTALLA];
static s16 spr_x[MAX_SPR_PANTALLA], spr_y[MAX_SPR_PANTALLA], spr_vx[MAX_SPR_PANTALLA];

void pantalla_sprites_reset() {
    for (u16 i = 0; i < MAX_SPR_PANTALLA; i++) {
        if (spr_pant[i]) SPR_releaseSprite(spr_pant[i]);
        spr_pant[i] = NULL;
    }
}

Sprite* pantalla_sprite(const SpriteDefinition* def, s16 x, s16 y, u16 pal, u16 anim, s16 vx, bool flip) {
    for (u16 i = 0; i < MAX_SPR_PANTALLA; i++) {
        if (spr_pant[i]) continue;
        Sprite* sp = SPR_addSprite(def, x, y, TILE_ATTR(pal, 1, FALSE, flip));
        if (!sp) return NULL;
        SPR_setAnim(sp, anim);
        spr_pant[i] = sp; spr_x[i] = x; spr_y[i] = y; spr_vx[i] = vx;
        return sp;
    }
    return NULL;
}

// Imagen de fondo a pantalla completa (plano B, paleta 0). Entre pantallas distintas hay fundido;
// si es la misma (moverse por un menú) solo se rehace el texto.
void pantalla_imagen(const Image* img) {
    pantalla_sprites_reset();
    titulo_parpadeo = FALSE;
    if (img == imagen_actual) { VDP_clearPlane(BG_A, TRUE); return; }
    fx_fundido_salida();
    imagen_actual = img;
    VDP_setEnable(FALSE);
    fx_scroll_juego(FALSE);
    VDP_clearPlane(BG_A, TRUE);
    VDP_clearPlane(BG_B, TRUE);
    PAL_setPalette(PAL0, img->palette->data, CPU);
    VDP_drawImageEx(BG_B, img, TILE_ATTR_FULL(PAL0, 0, 0, 0, TILE_USER_INDEX), 0, 0, FALSE, DMA);
    presentar_pendiente = TRUE;
}

void pantalla_olvidar_imagen() { imagen_actual = NULL; }

// se llama cada frame desde el bucle principal: cuando la pantalla nueva está lista, funde desde negro
void pantalla_presentar() {
    if (!presentar_pendiente) return;
    presentar_pendiente = FALSE;
    fx_fundido_entrada();
}

void texto_centrado(const char* txt, u16 y) {
    VDP_drawText(txt, (40 - strlen(txt)) / 2, y);
}

// Colores de texto de los menús: PAL0 blanco (seleccionado), PAL1 dorado (títulos), PAL3 gris (resto).
// El índice 13 de cada paleta es el color del panel: la fuente opaca se funde con él.
static void menu_paletas(const Image* img) {
    u16 panel = img->palette->data[13];
    PAL_setColor(16 + 13, panel); PAL_setColor(16 + 14, 0); PAL_setColor(16 + 15, RGB24_TO_VDPCOLOR(0xFFD860));
    PAL_setColor(48 + 13, panel); PAL_setColor(48 + 14, 0); PAL_setColor(48 + 15, RGB24_TO_VDPCOLOR(0x8890A8));
}
static void menu_texto(const char* txt, u16 x, u16 y, u16 pal) {
    VDP_setTextPalette(pal);
    VDP_drawText(txt, x, y);
    VDP_setTextPalette(PAL0);
}
static void menu_opcion(const char* txt, u16 x, u16 y, bool sel) {
    menu_texto(sel ? ">" : " ", x, y, PAL0);
    menu_texto(txt, x + 2, y, sel ? PAL0 : PAL3);
}
// Filas de menú al estilo comercial: la elegida lleva una barra de color (espacios opacos de la fuente
// con la paleta PAL2) y el valor entre flechas; las demás, etiqueta gris y valor en blanco.
#define FILA_X0 3
#define FILA_ANCHO 34
static void menu_resalte() {
    PAL_setColor(32 + 13, RGB24_TO_VDPCOLOR(0x3C54A0)); PAL_setColor(32 + 14, 0); PAL_setColor(32 + 15, 0xEEE);
}
static void menu_fila(u16 y, const char* etiqueta, const char* valor, bool sel, bool activa) {
    char buf[FILA_ANCHO + 1];
    memset(buf, ' ', FILA_ANCHO); buf[FILA_ANCHO] = 0;
    u16 le = strlen(etiqueta);
    if (!valor || !valor[0]) {                          // fila de acción: etiqueta centrada
        memcpy(buf + (FILA_ANCHO - le) / 2, etiqueta, le);
        menu_texto(buf, FILA_X0, y, sel ? PAL2 : (activa ? PAL1 : PAL3));
        return;
    }
    memcpy(buf + 1, etiqueta, le);
    if (sel) {
        u16 lv = strlen(valor);
        u16 x = FILA_ANCHO - 2 - lv - 2;
        buf[x] = '<'; memcpy(buf + x + 2, valor, lv); buf[x + 2 + lv + 1] = '>';
        menu_texto(buf, FILA_X0, y, PAL2);
        return;
    }
    menu_texto(buf, FILA_X0, y, PAL3);
    if (ES_DEMO && !activa) { menu_texto(valor, FILA_X0 + FILA_ANCHO - 3 - strlen(valor), y, PAL3); return; }
    menu_texto(activa ? valor : "--", FILA_X0 + FILA_ANCHO - 3 - (activa ? strlen(valor) : 2), y, activa ? PAL0 : PAL3);
}
static void menu_descripcion(const char* a, const char* b, u16 y) {
    char buf[FILA_ANCHO + 1];
    memset(buf, ' ', FILA_ANCHO); buf[FILA_ANCHO] = 0;
    menu_texto(buf, FILA_X0, y, PAL0); menu_texto(buf, FILA_X0, y + 2, PAL0);
    menu_texto(a, (40 - strlen(a)) / 2, y, PAL0);
    if (b) menu_texto(b, (40 - strlen(b)) / 2, y + 2, PAL3);
}

static void icono_item(u16 base, u16 item, u16 col, u16 fila) {
    u16 t = base + item * 4;
    VDP_setTileMapXY(BG_A, TILE_ATTR_FULL(PAL2, 1, 0, 0, t),     col,     fila);
    VDP_setTileMapXY(BG_A, TILE_ATTR_FULL(PAL2, 1, 0, 0, t + 1), col + 1, fila);
    VDP_setTileMapXY(BG_A, TILE_ATTR_FULL(PAL2, 1, 0, 0, t + 2), col,     fila + 1);
    VDP_setTileMapXY(BG_A, TILE_ATTR_FULL(PAL2, 1, 0, 0, t + 3), col + 1, fila + 1);
}

// Animación de las pantallas: sprites que andan o se mueven en el sitio, "PULSA START" parpadeando
// y un brillo que recorre el logo del título cada pocos segundos.
void pantalla_actualizar() {
    static u16 t = 0;
    t++;
    for (u16 i = 0; i < MAX_SPR_PANTALLA; i++) {
        Sprite* sp = spr_pant[i];
        if (!sp) continue;
        if ((t & 7) == 0) SPR_nextFrame(sp);
        if (spr_vx[i] != 0 && (t & 1)) {
            spr_x[i] += spr_vx[i];
            if (spr_x[i] > 336) spr_x[i] -= 400;
        }
        s16 dy = (sp->definition == &chick_sprite) ? (((t + i * 5) & 15) < 4 ? -2 : 0) : 0;
        SPR_setPosition(sp, spr_x[i], spr_y[i] + dy);
    }
    if (estado_actual == ESTADO_TITULO && imagen_actual == &bg_title && !PAL_isDoingFade()) {
        u16 f = t % 240;
        if (f < 12) {
            for (u16 c = 10; c <= 12; c++) {
                u16 o = bg_title.palette->data[c];
                PAL_setColor(c, (f >= 2 && f < 10) ? (o | 0x0444) : o);
            }
        }
    }
    if (titulo_parpadeo) {
        u16 fila = (estado_actual == ESTADO_TITULO) ? 17 : 24;
        if ((t & 31) == 0) texto_centrado(T("PULSA START", "PRESS START"), fila);
        else if ((t & 31) == 20) VDP_clearText(13, fila, 14);
    }
}

// ------------------------------------------------------------------ idioma
void mostrar_idioma() {
    pantalla_imagen(&bg_idioma);
    VDP_loadFont(&ts_font_menu, DMA);
    menu_paletas(&bg_idioma);
    PAL_setPalette(PAL2, pal_items.data, CPU);
    menu_texto("IDIOMA / LANGUAGE", 11, 12, PAL1);
    menu_opcion("CASTELLANO", 13, 15, idioma == 0);
    menu_opcion("ENGLISH", 13, 17, idioma == 1);
    pantalla_sprite(&hero_sprite, 152, 160, PAL2, ANIM_ABAJO, 0, FALSE);
    musica_segun_estado(ESTADO_IDIOMA);
}

// ------------------------------------------------------------------ título
void mostrar_pantalla_titulo() {
    pantalla_imagen(&bg_title);
    VDP_loadFont(&ts_font, DMA);
    VDP_setTextPalette(PAL0);
    PAL_setPalette(PAL2, pal_items.data, CPU);
    PAL_setPalette(PAL3, hunter_sprite.palette->data, CPU);
    // desfile: el pájaro con sus polluelos huyendo del cazador
    pantalla_sprite(&hero_sprite, -24, 160, PAL2, ANIM_LADO, 1, FALSE);
    for (u16 i = 0; i < 3; i++) pantalla_sprite(&chick_sprite, -48 - i * 18, 160, PAL2, 0, 1, FALSE);
    pantalla_sprite(&hunter_sprite, -150, 152, PAL3, ANIM_LADO, 1, FALSE);
    texto_centrado("(C) 2026 RETROPLAYING BCN", 26);
    if (ES_DEMO) texto_centrado(T("- VERSION DEMO -", "- DEMO VERSION -"), 15);
    musica_segun_estado(ESTADO_TITULO);
    titulo_parpadeo = TRUE;
}

// ------------------------------------------------------------------ menú principal
u16 menu_sel = 5;

bool menu_fila_activa(u16 f) {
    if (ES_DEMO) return f == 2 || f == 3 || f == 5;               // la demo: solo dificultad, idioma y empezar
    return modo_jugadores == 0 || (f != 1 && f != 2 && f != 4);
}

void mostrar_menu_opciones() {
    char buf[40];
    pantalla_imagen(IMG(bg_opciones));
    VDP_loadFont(&ts_font_menu, DMA);
    menu_paletas(IMG(bg_opciones));
    menu_resalte();
    musica_segun_estado(ESTADO_MENU);

    sprintf(buf, T("PARTIDAS %-4ld       RECORD %06ld", "GAMES %-4ld          RECORD %06ld"), total_partidas, puntuacion_maxima);
    menu_texto(buf, 4, 6, PAL3);

    static const char* dif_es[3] = { "FACIL", "NORMAL", "DIFICIL" };
    static const char* dif_en[3] = { "EASY", "NORMAL", "HARD" };
    menu_fila(8,  T("JUGADORES", "PLAYERS"), modo_jugadores ? T("2 JUGADORES", "2 PLAYERS") : T("1 JUGADOR", "1 PLAYER"), menu_sel == 0, TRUE);
    menu_fila(10, T("MODO", "MODE"), modo_juego_seleccionada ? T("LIBRE", "FREE") : T("HISTORIA", "STORY"), menu_sel == 1, menu_fila_activa(1));
    menu_fila(12, T("DIFICULTAD", "DIFFICULTY"), idioma ? dif_en[d_sel] : dif_es[d_sel], menu_sel == 2, menu_fila_activa(2));
    menu_fila(14, T("IDIOMA", "LANGUAGE"), idioma ? "ENGLISH" : "CASTELLANO", menu_sel == 3, TRUE);
    menu_fila(16, T("INTRODUCIR PASSWORD", "ENTER PASSWORD"), NULL, menu_sel == 4, menu_fila_activa(4));
    menu_fila(18, T("EMPEZAR PARTIDA", "START GAME"), NULL, menu_sel == 5, TRUE);
    menu_texto(T("ARR/ABA ELEGIR   IZQ/DER CAMBIAR", "UP/DOWN SELECT  LEFT/RIGHT CHANGE"), T(4, 3), 20, PAL3);

    // descripción de la opción elegida
    switch (menu_sel) {
        case 0:
            if (modo_jugadores) menu_descripcion(T("UNO ES EL PAJARO Y OTRO EL CAZADOR", "ONE IS THE BIRD, ONE THE HUNTER"), T("MAS OPCIONES TRAS START", "MORE OPTIONS AFTER START"), 23);
            else menu_descripcion(T("TU CONTRA EL CAZADOR DE LA CPU", "YOU AGAINST THE CPU HUNTER"), NULL, 23);
            break;
        case 1:
            if (modo_juego_seleccionada) menu_descripcion(T("UNA PARTIDA RAPIDA", "A QUICK GAME"), T("EN UN LABERINTO AL AZAR", "IN A RANDOM MAZE"), 23);
            else menu_descripcion(T("4 MUNDOS DE 6 FASES", "4 WORLDS OF 6 STAGES"), T("CADA MUNDO ACABA CON UN JEFE", "EACH WORLD ENDS WITH A BOSS"), 23);
            break;
        case 2:
            if (d_sel == 0) menu_descripcion(T("2 MINUTOS Y 5 POLLUELOS", "2 MINUTES AND 5 CHICKS"), T("POR FASE", "PER STAGE"), 23);
            else if (d_sel == 1) menu_descripcion(T("3 MINUTOS Y 10 POLLUELOS", "3 MINUTES AND 10 CHICKS"), T("POR FASE", "PER STAGE"), 23);
            else menu_descripcion(T("5 MINUTOS Y 15 POLLUELOS", "5 MINUTES AND 15 CHICKS"), T("POR FASE", "PER STAGE"), 23);
            break;
        case 3: menu_descripcion(T("IDIOMA DE LOS TEXTOS", "LANGUAGE OF ALL TEXTS"), NULL, 23); break;
        case 4: menu_descripcion(T("EMPIEZA EN EL JEFE DE UN MUNDO", "START AT A WORLD BOSS"), T("CON SU PASSWORD", "WITH ITS PASSWORD"), 23); break;
        default:
            if (ES_DEMO) menu_descripcion(T("DEMO: EL MUNDO DEL BOSQUE", "DEMO: THE FOREST WORLD"), T("JUEGO COMPLETO EN ITCH.IO", "FULL GAME ON ITCH.IO"), 23);
            else menu_descripcion(T("PULSA START PARA JUGAR", "PRESS START TO PLAY"), NULL, 23);
            break;
    }
}

// ------------------------------------------------------------------ cómo jugar
void mostrar_pantalla_como_jugar() {
    const Image* img = IMG(bg_como_jugar);
    pantalla_imagen(img);
    VDP_loadFont(&ts_font_menu, DMA);
    menu_paletas(img);
    PAL_setPalette(PAL2, pal_items.data, CPU);
    u16 base = TILE_USER_INDEX + img->tileset->numTile;    // iconos de los objetos, justo detrás de la imagen
    VDP_loadTileSet(&ts_items, base, DMA);
    musica_segun_estado(ESTADO_COMO_JUGAR);

    icono_item(base, ITEM_POLLUELO, 2, 6);
    menu_texto(T("RECOGE LOS POLLUELOS Y LLEVALOS", "PICK UP THE CHICKS AND BRING"), 5, 6, PAL0);
    menu_texto(T("AL NIDO. CADA FASE DA UNA VIDA.", "THEM HOME. EACH STAGE = 1 LIFE."), 5, 7, PAL0);
    PAL_setPalette(PAL3, hunter_sprite.palette->data, CPU);
    pantalla_sprite(&hunter_sprite, 12, 70, PAL3, ANIM_ABAJO, 0, FALSE);
    menu_texto(T("SI EL CAZADOR TE PILLA, TUS", "IF THE HUNTER CATCHES YOU, YOUR"), 5, 9, PAL0);
    menu_texto(T("POLLUELOS ESCAPAN. SIN NINGUNO", "CHICKS RUN OFF. WITH NONE BEHIND"), 5, 10, PAL0);
    menu_texto(T("DETRAS, PIERDES UNA VIDA.", "YOU, YOU LOSE A LIFE."), 5, 11, PAL0);
    icono_item(base, ITEM_HUEVO, 2, 13);
    menu_texto(T("HUEVO: LANZALO CON A O B PARA", "EGG: THROW IT WITH A OR B TO"), 5, 13, PAL1);
    menu_texto(T("ATURDIR AL CAZADOR (Y SU RABIA).", "STUN THE HUNTER (AND HIS RAGE)."), 5, 14, PAL1);
    icono_item(base, ITEM_RELOJ, 2, 16);
    menu_texto(T("RELOJ: FRENA AL CAZADOR.", "CLOCK: SLOWS THE HUNTER DOWN."), 5, 16, PAL0);
    icono_item(base, ITEM_RAYO, 2, 18);
    menu_texto(T("RAYO: CORRES EL DOBLE.", "BOLT: YOU RUN TWICE AS FAST."), 5, 18, PAL0);
    icono_item(base, ITEM_GEMA, 2, 20);
    menu_texto(T("GEMA: 250 PUNTOS EXTRA.", "GEM: 250 BONUS POINTS."), 5, 20, PAL0);
    menu_texto(T("CADA MUNDO ACABA CON UN JEFE:", "EVERY WORLD ENDS WITH A BOSS:"), 5, 22, PAL1);
    menu_texto(T("VENCELO A HUEVAZOS!", "BEAT IT WITH EGGS!"), 5, 23, PAL1);
    menu_texto(T("PULSA START", "PRESS START"), 14, 25, PAL0);
}

// ------------------------------------------------------------------ versus
void mostrar_menu_versus() {
    char buf[40];
    pantalla_imagen(&bg_versus);
    VDP_loadFont(&ts_font_menu, DMA);
    menu_paletas(&bg_versus);
    menu_resalte();
    musica_segun_estado(ESTADO_MENU_VERSUS);

    static const char* papeles_es[3] = { "J1 PAJARO", "J2 PAJARO", "ALTERNAR" };
    static const char* papeles_en[3] = { "P1 BIRD", "P2 BIRD", "ALTERNATE" };
    static const u16 segs[4] = { 60, 90, 120, 180 };
    const char* nombre;
    switch (versus_mundo_idx) {
        case 0: nombre = T("BOSQUE", "FOREST"); break;
        case 1: nombre = T("VOLCAN", "VOLCANO"); break;
        case 2: nombre = T("MAR", "SEA"); break;
        case 3: nombre = T("CIELO", "SKY"); break;
        default: nombre = T("AL AZAR", "RANDOM"); break;
    }
    menu_fila(6, "BATTLE ROYALE", modo_battle_royale ? T("SI", "ON") : "NO", versus_sel == 0, TRUE);
    menu_fila(8, T("PAPELES", "ROLES"), idioma ? papeles_en[versus_papeles] : papeles_es[versus_papeles], versus_sel == 1, TRUE);
    sprintf(buf, T("%d SEG", "%d SEC"), segs[versus_tiempo_idx]);
    menu_fila(10, T("TIEMPO DE RONDA", "ROUND TIME"), buf, versus_sel == 2, TRUE);
    sprintf(buf, "%d", versus_victorias_req);
    menu_fila(12, T("AL MEJOR DE", "BEST OF"), buf, versus_sel == 3, TRUE);
    menu_fila(14, T("ESCENARIO", "STAGE"), nombre, versus_sel == 4, TRUE);
    menu_fila(16, T("VOLVER AL MENU", "BACK TO MENU"), NULL, versus_sel == 5, TRUE);

    menu_texto(T("PULSA START PARA EMPEZAR", "PRESS START TO BEGIN"), T(8, 10), 18, PAL0);
    if (versus_papeles == 2) menu_texto(T("LOS PAPELES CAMBIAN CADA RONDA", "ROLES SWAP EVERY ROUND"), T(5, 9), 21, PAL1);
    else if (versus_papeles == 0) menu_texto(T("MANDO 1: PAJARO   2: CAZADOR", "PAD 1: BIRD   PAD 2: HUNTER"), T(6, 7), 21, PAL1);
    else menu_texto(T("MANDO 1: CAZADOR   2: PAJARO", "PAD 1: HUNTER   PAD 2: BIRD"), T(6, 7), 21, PAL1);
    menu_texto(T("PAJARO A/B: HUEVO (ATURDE)", "BIRD A/B: EGG (STUNS)"), T(7, 10), 23, PAL3);
    menu_texto(T("CAZADOR A/B: RED (ENREDA)", "HUNTER A/B: NET (TANGLES)"), T(7, 8), 25, PAL3);
}

// ------------------------------------------------------------------ intro de cada mundo
void mostrar_intro_mundo_actual() {
    const Image* img = IMG(bg_intro_bosque);
    if (mundo_actual == MUNDO_VOLCAN)       img = IMG(bg_intro_volcan);
    else if (mundo_actual == MUNDO_MARINO)  img = IMG(bg_intro_acuatico);
    else if (mundo_actual == MUNDO_CELESTE) img = IMG(bg_intro_celeste);
    const SpriteDefinition* enemigo = enemigo_del_mundo();
    pantalla_imagen(img);
    VDP_loadFont(&ts_font, DMA);
    VDP_setTextPalette(PAL0);
    PAL_setPalette(PAL2, pal_items.data, CPU);
    PAL_setPalette(PAL3, enemigo->palette->data, CPU);
    pantalla_sprite(&hero_sprite, 104, 150, PAL2, ANIM_LADO, 0, FALSE);
    pantalla_sprite(&chick_sprite, 84, 150, PAL2, 0, 0, FALSE);
    pantalla_sprite(enemigo, 196, 142, PAL3, ANIM_LADO, 0, TRUE);
    musica_segun_estado(ESTADO_INTRO);
    titulo_parpadeo = TRUE;
}

// ------------------------------------------------------------------ historia (4 viñetas, texto a máquina)
static const char* const historia_es[4][2] = {
    { "EN LO MAS PROFUNDO DEL BOSQUE,",     "FLIKI CUIDABA DE SUS POLLUELOS." },
    { "PERO UNA NOCHE LLEGO EL CAZADOR...", "Y LOS POLLUELOS HUYERON ASUSTADOS!" },
    { "AHORA ESTAN PERDIDOS POR BOSQUES,",  "VOLCANES, MARES Y CIELOS." },
    { "AYUDA A FLIKI A LLEVARLOS A CASA",  "SIN QUE EL CAZADOR LOS ATRAPE!" },
};
static const char* const historia_en[4][2] = {
    { "DEEP IN THE FOREST, FLIKI LOOKED ",  "AFTER HER LITTLE CHICKS." },
    { "BUT ONE NIGHT THE HUNTER CAME...",   "AND THE CHICKS FLED IN FRIGHT!" },
    { "NOW THEY ARE LOST IN FORESTS,",      "VOLCANOES, SEAS AND SKIES." },
    { "HELP FLIKI BRING THEM HOME",         "BEFORE THE HUNTER CATCHES THEM!" },
};
static u16 hist_panel, hist_t;
#define HIST_COL   3
#define HIST_FILA1 22
#define HIST_FILA2 24

static void historia_vineta(u16 n) {
    static const Image* const fondos[4] = { &bg_hist1, &bg_hist2, &bg_hist3, &bg_hist4 };
    hist_panel = n; hist_t = 0;
    pantalla_imagen(fondos[n]);
    VDP_loadFont(&ts_font_menu, DMA);
    VDP_setTextPalette(PAL0);
    PAL_setPalette(PAL2, pal_items.data, CPU);
    PAL_setPalette(PAL3, hunter_sprite.palette->data, CPU);
    switch (n) {
        case 0:   // Flicki feliz junto al nido con sus polluelos
            pantalla_sprite(&hero_sprite, 108, 138, PAL2, ANIM_FELIZ, 0, FALSE);
            for (u16 i = 0; i < 3; i++) pantalla_sprite(&chick_sprite, 140 + i * 14, 140, PAL2, 0, 0, FALSE);
            break;
        case 1:   // llega el cazador y los polluelos salen corriendo
            pantalla_sprite(&hero_sprite, 108, 138, PAL2, ANIM_HERIDO, 0, FALSE);
            pantalla_sprite(&hunter_sprite, 330, 130, PAL3, ANIM_LADO, -1, TRUE);
            for (u16 i = 0; i < 3; i++) pantalla_sprite(&chick_sprite, 150 + i * 14, 140, PAL2, 0, 2, FALSE);
            break;
        case 2:   // Flicki recorre el mapa de los cuatro mundos
            pantalla_sprite(&hero_sprite, 40, 100, PAL2, ANIM_LADO, 1, FALSE);
            break;
        default:  // ¡a por ellos!
            pantalla_sprite(&hero_sprite, 152, 120, PAL2, ANIM_FELIZ, 0, FALSE);
            pantalla_sprite(&chick_sprite, 120, 126, PAL2, 0, 0, FALSE);
            pantalla_sprite(&chick_sprite, 188, 126, PAL2, 0, 0, FALSE);
            break;
    }
}

void mostrar_historia(bool desde_menu) {
    historia_desde_menu = desde_menu;
    estado_actual = ESTADO_HISTORIA;
    musica_segun_estado(ESTADO_HISTORIA);
    historia_vineta(0);
}

// devuelve TRUE cuando la historia ha terminado
bool historia_actualizar() {
    const char* const* lineas = idioma ? historia_en[hist_panel] : historia_es[hist_panel];
    hist_t++;
    u16 n0 = strlen(lineas[0]), n1 = strlen(lineas[1]);
    u16 c = hist_t / 2;                                   // una letra cada 2 frames
    if ((hist_t & 1) == 0 && c >= 1 && c <= n0 + n1) {
        char ch[2] = { 0, 0 };
        if (c <= n0) { ch[0] = lineas[0][c - 1]; VDP_drawText(ch, HIST_COL + c - 1, HIST_FILA1); }
        else { ch[0] = lineas[1][c - n0 - 1]; VDP_drawText(ch, HIST_COL + c - n0 - 1, HIST_FILA2); }
        if (ch[0] != ' ' && (c & 3) == 0) sonido(SFX_CLICK);
    }
    if (hist_t > (n0 + n1) * 2 + 200) {
        if (hist_panel < 3) historia_vineta(hist_panel + 1);
        else return TRUE;
    }
    return FALSE;
}

// ------------------------------------------------------------------ desenlaces
void mostrar_pantalla_continue() {
    finalizar_partida();
    estado_actual = ESTADO_CONTINUE;
    pantalla_imagen(&bg_continue);
    VDP_loadFont(&ts_font, DMA);
    VDP_setTextPalette(PAL0);
    PAL_setPalette(PAL2, pal_items.data, CPU);
    char buf[40];
    if (vidas == 1) strcpy(buf, T("TE QUEDA 1 VIDA", "1 LIFE LEFT"));
    else sprintf(buf, T("TE QUEDAN %d VIDAS", "%d LIVES LEFT"), vidas);
    texto_centrado(buf, 12);
    if (password_mundo >= 0) {
        sprintf(buf, "PASSWORD: %s", password_de(password_mundo, d_sel));
        texto_centrado(buf, 14);
    }
    pantalla_sprite(&hero_sprite, 152, 160, PAL2, ANIM_HERIDO, 0, FALSE);
    musica_segun_estado(ESTADO_CONTINUE);
    titulo_parpadeo = TRUE;
}

void mostrar_game_over() {
    finalizar_partida();
    estado_actual = ESTADO_GAMEOVER;
    pantalla_imagen(&bg_game_over);
    VDP_loadFont(&ts_font, DMA);
    VDP_setTextPalette(PAL0);
    PAL_setPalette(PAL2, pal_items.data, CPU);
    PAL_setPalette(PAL3, hunter_sprite.palette->data, CPU);
    char buf[40];
    sprintf(buf, T("PUNTOS %06ld   RECORD %06ld", "SCORE %06ld   RECORD %06ld"), flicky.puntuacion, puntuacion_maxima);
    texto_centrado(buf, 12);
    if (password_mundo >= 0) {
        sprintf(buf, T("PASSWORD DEL JEFE: %s", "BOSS PASSWORD: %s"), password_de(password_mundo, d_sel));
        texto_centrado(buf, 14);
    }
    pantalla_sprite(&hunter_sprite, 176, 152, PAL3, ANIM_LADO, 0, TRUE);
    pantalla_sprite(&hero_sprite, 136, 160, PAL2, ANIM_HERIDO, 0, FALSE);
    musica_segun_estado(ESTADO_GAMEOVER);
    titulo_parpadeo = TRUE;
}

void mostrar_enhorabuena() {
    estado_actual = ESTADO_FINJUEGO;
    pantalla_imagen(IMG(bg_fin_juego));
    VDP_loadFont(&ts_font, DMA);
    VDP_setTextPalette(PAL0);
    PAL_setPalette(PAL2, pal_items.data, CPU);
    char buf[40];
    sprintf(buf, T("PUNTOS %06ld", "SCORE %06ld"), flicky.puntuacion);
    texto_centrado(buf, 15);
    pantalla_sprite(&hero_sprite, 152, 150, PAL2, ANIM_FELIZ, 0, FALSE);
    for (u16 i = 0; i < 4; i++) pantalla_sprite(&chick_sprite, 104 + i * 32 + (i >= 2 ? 16 : 0), 158, PAL2, 0, 0, FALSE);
    musica_segun_estado(ESTADO_FINJUEGO);
    titulo_parpadeo = TRUE;
}

// Final de la demo: tras vencer al jefe del bosque
void mostrar_fin_demo() {
    estado_actual = ESTADO_FINJUEGO;
    pantalla_imagen(IMG(bg_fin_demo));
    VDP_loadFont(&ts_font, DMA);
    VDP_setTextPalette(PAL0);
    PAL_setPalette(PAL2, pal_items.data, CPU);
    char buf[40];
    sprintf(buf, T("PUNTOS %06ld", "SCORE %06ld"), flicky.puntuacion);
    texto_centrado(buf, 12);
    texto_centrado(T("EL JUEGO COMPLETO TIENE 4 MUNDOS,", "THE FULL GAME HAS 4 WORLDS,"), 14);
    texto_centrado(T("4 JEFES Y MODO VERSUS", "4 BOSSES AND A VERSUS MODE"), 16);
    texto_centrado(T("YA EN ITCH.IO", "OUT NOW ON ITCH.IO"), 18);
    pantalla_sprite(&hero_sprite, 152, 150, PAL2, ANIM_FELIZ, 0, FALSE);
    for (u16 i = 0; i < 4; i++) pantalla_sprite(&chick_sprite, 104 + i * 32 + (i >= 2 ? 16 : 0), 158, PAL2, 0, 0, FALSE);
    musica_segun_estado(ESTADO_FINJUEGO);
    titulo_parpadeo = TRUE;
}

void mostrar_ganador_versus() {
    PAL_setPalette(PAL2, pal_items.data, CPU);
    if (ganador_fue_pajaro) {                          // la imagen del papel con el que ganó el último punto
        pantalla_imagen(IMG(bg_pajaro_ganador));
        pantalla_sprite(&hero_sprite, 152, 150, PAL2, ANIM_FELIZ, 0, FALSE);
    } else {
        pantalla_imagen(IMG(bg_cazador_ganador));
        const SpriteDefinition* def = enemigo_del_mundo();   // el enemigo del último escenario
        PAL_setPalette(PAL3, def->palette->data, CPU);
        pantalla_sprite(def, 148, 144, PAL3, ANIM_ABAJO, 0, FALSE);
    }
    PAL_setPalette(PAL2, pal_items.data, CPU);
    VDP_loadFont(&ts_font, DMA);
    VDP_setTextPalette(PAL0);
    char buf[40];
    bool gana_j1 = victorias_j1 > victorias_j2;
    sprintf(buf, T("GANA EL JUGADOR %d", "PLAYER %d WINS"), gana_j1 ? 1 : 2);
    texto_centrado(buf, 11);
    sprintf(buf, T("J1  %ld - %ld  J2", "P1  %ld - %ld  P2"), victorias_j1, victorias_j2);
    texto_centrado(buf, 13);
    musica_segun_estado(ESTADO_FINJUEGO);
    titulo_parpadeo = TRUE;
}

// ------------------------------------------------------------------ password
static char clave[5] = "AAAA";
static u16 clave_pos = 0;
static s16 clave_error = 0;

static void password_dibujar() {
    char buf[2] = { 0, 0 };
    for (u16 i = 0; i < 4; i++) {
        buf[0] = clave[i];
        menu_texto(buf, 16 + i * 2, 13, i == clave_pos ? PAL1 : PAL0);
        menu_texto(i == clave_pos ? "^" : " ", 16 + i * 2, 14, PAL1);
    }
    menu_texto(clave_error ? T("PASSWORD INCORRECTO", "WRONG PASSWORD") : "                   ", T(11, 13), 17, PAL3);
}

void mostrar_password() {
    estado_actual = ESTADO_PASSWORD;
    pantalla_imagen(IMG(bg_opciones));
    VDP_loadFont(&ts_font_menu, DMA);
    menu_paletas(IMG(bg_opciones));
    musica_segun_estado(ESTADO_MENU);
    clave_pos = 0; clave_error = 0;
    menu_texto("PASSWORD", 16, 8, PAL1);
    menu_texto(T("CONTINUA DESDE EL JEFE DE UN MUNDO", "CONTINUE FROM A WORLD BOSS"), T(3, 7), 10, PAL3);
    menu_texto(T("ARR/ABA: LETRA   IZQ/DER: MOVER", "UP/DOWN: LETTER   LEFT/RIGHT: MOVE"), T(4, 3), 21, PAL3);
    menu_texto(T("START: ACEPTAR    B: VOLVER", "START: OK          B: BACK"), T(6, 6), 23, PAL1);
    password_dibujar();
}

void password_entrada(u16 pulsado) {
    if (pulsado & BUTTON_UP)         clave[clave_pos] = (clave[clave_pos] == 'Z') ? 'A' : clave[clave_pos] + 1;
    else if (pulsado & BUTTON_DOWN)  clave[clave_pos] = (clave[clave_pos] == 'A') ? 'Z' : clave[clave_pos] - 1;
    else if (pulsado & BUTTON_LEFT)  clave_pos = (clave_pos + 3) & 3;
    else if (pulsado & (BUTTON_RIGHT | BUTTON_A | BUTTON_C)) clave_pos = (clave_pos + 1) & 3;
    else if (pulsado & BUTTON_B)     { sonido(SFX_CLICK); estado_actual = ESTADO_MENU; mostrar_menu_opciones(); return; }
    else if (pulsado & BUTTON_START) {
        u16 m, d;
        if (password_validar(clave, &m, &d)) {
            sonido(SFX_META);
            // empieza la partida en el jefe de ese mundo
            total_partidas++;
            modo_jugadores = 0; modo_juego_seleccionada = 0;
            d_sel = d; mundo_actual = m; fase_actual = FASE_JEFE;
            vidas = 2; municion = 2;
            flicky.puntuacion = 0; proximo_hito_vida = PUNTOS_VIDA_EXTRA;
            max_polluelos_nivel = (d_sel == 0) ? 5 : ((d_sel == 1) ? 10 : 15);
            password_mundo = m;
            estado_actual = ESTADO_INTRO;
            mostrar_intro_mundo_actual();
            return;
        }
        sonido(SFX_ATRAPADO);
        clave_error = 1;
        password_dibujar();
        return;
    } else return;
    sonido(SFX_CLICK);
    clave_error = 0;
    password_dibujar();
}
