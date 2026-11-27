// =====================================================================
//  HELLO KITTY CYBERPUNK BARITONE   |   1:1, миллиметры
//  Мензура 27" (685.8 мм), 24 лада, bolt-on, референс ESP LTD MHB-400
//  OpenSCAD >= 2019. Проверено на 2021.01.
//
//  Система координат:
//    X = 0  - линия верхнего порожка (nut), гриф/корпус -> +X
//    Y = 0  - ось струн, басовая струна (E) на +Y
//    Z = 0  - верхняя плоскость деки; дека занимает Z = -42 .. 0
//
//  Все позиции вынесены в блоки переменных - двигай цифрами.
// =====================================================================

/* [Видимость модулей] */
show_body        = true;   // дека со всеми полостями и скосами
show_neck        = true;   // вал, пятка, накладка, лады, точки, порожек
show_headstock   = true;   // пэдл-голова 13 град, контур 3+3
show_tuners      = true;   // 6 локовых колков 3L+3R
show_strings     = true;   // струны EB 13-72
show_bridge      = true;   // hardtail Wilkinson-типа
show_ferrules    = true;   // феррулы string-through на задней стороне
show_pickups     = true;   // 2 хамбакера в плоских рамках
show_neckplate   = true;   // изогнутая пластина + винты + прокладка
show_passive     = true;   // ручки, свитч, киллсвитч, джек, стрэплоки
show_cyber       = true;   // ESP32-S3, экран, ЦАП, SD, MPU, АКБ, TP4056
show_cover       = true;   // задняя крышка отсека электроники
show_wires       = true;   // жгуты проводов в каналах
show_pickguard   = false;  // пикгард (опция)
cut_head_profile = false;  // true = вырезать контур 3+3 из пэдла

/* [Качество рендера] */
$fn = 48;
eps = 0.05;

// ---------------------------------------------------------------
//  МЕНЗУРА И ЛАДЫ
// ---------------------------------------------------------------
SCALE_LEN  = 685.8;        // 27 дюймов точно
FRET_COUNT = 24;
function fret_x(n) = SCALE_LEN * (1 - pow(2, -n/12));

// ---------------------------------------------------------------
//  ГРИФ
// ---------------------------------------------------------------
NUT_W       = 42;     // ширина верхнего порожка
FB_LEN      = 522;    // конец накладки (лад 24 = 514.35, запас 7.65)
FB_HEEL_W   = 57.5;   // ширина накладки у конца
FB_T        = 6;      // толщина накладки
FB_TOP_Z    = 14;     // верхняя плоскость накладки
FB_R        = 406.4;  // радиус накладки 16"
FRET_T      = 1.3;    // ширина короны ладового порожка
FRET_H      = 2.4;    // высота порожка над накладкой
STR_Z_NUT   = 17.3;   // высота оси струны у порожка (низкая E чистит лад 1)

POCKET_X0   = 393;  POCKET_X1 = 478;  POCKET_W = 56.5;  POCKET_D = 16;
HEEL_X0     = 398;  HEEL_X1   = 473;  HEEL_W   = 55.5;  HEEL_T   = 24;
SHAFT_T_NUT = 18.5; // толщина вала у порожка (у пятки 24 = HEEL_T)

// Голова: пэдл под переделку в 3+3 (стиль ESP/LTD)
HS_ANG      = 13;          // угол наклона головы
HS_LEN      = 186;  HS_W = 58;  HS_T = 21;
HS_HOLE_X   = [-40, -78, -116];   // оси колков (локальные X головы)
HS_HOLE_Y   = 17.5;               // смещение от оси
HS_HOLE_D   = 10;                 // диаметр под колки

// Контур головы 3+3 (гравировка на пэдле / опциональный вырез)
ESP_PTS = [
  [0,24],[-28,28.5],[-62,29],[-98,27.5],[-128,23],[-152,15],[-170,5],
  [-177,-2],[-170,-9],[-150,-16],[-124,-23],[-94,-27.5],[-58,-29],
  [-26,-28.5],[0,-24]
];

// ---------------------------------------------------------------
//  СТРУНЫ  Ernie Ball 13-72
// ---------------------------------------------------------------
STR_D      = [0.33, 0.43, 0.66, 0.91, 1.32, 1.83]; // диаметры, мм
STR_SP_BR  = 10.5;         // шаг струн у бриджа
BR_SPREAD  = 52.5;         // размах 1-6 у бриджа (5 x 10.5)
NUT_SPREAD = 35;           // размах 1-6 у порожка
function br_y(i)  =  BR_SPREAD/2  - STR_SP_BR*i;   // i=0..5, басовая +Y
function nut_y(i) =  NUT_SPREAD/2 - 7*i;

// ---------------------------------------------------------------
//  КОРПУС (референс MHB-400: острый верхний рог, глубокий вырез)
// ---------------------------------------------------------------
BODY_T = 42;               // толщина деки
CHAMF  = 7;                // скос верхней кромки
RND_R  = 12;               // сглаживание контура

BODY_PTS = [
  // басовая сторона (+Y): удлиненный рог, вогнутая внутренняя кромка
  [393,27],[391,50],[392,78],[397,105],[407,128],[422,148],[442,166],
  [460,180],[470,192],[482,184],[505,176],[560,170],[620,162],[668,152],
  [742,142],[828,148],[897,136],[937,92],[949,40],[951,0],
  // нижняя сторона (−Y): глубокий вырез под 24 лад
  [945,-58],[928,-102],[893,-148],[828,-161],[755,-159],[685,-153],
  [625,-128],[575,-95],[532,-64],[485,-78],[438,-106],[398,-130],
  [368,-112],[378,-98],[384,-78],[390,-52],[393,-27]
];

// Скосы под правую руку (верхний бок, тычковая сторона) и под живот (спина)
ARM_BEVEL   = [625, 805, -157, 44, 48];   // x0, x1, yc, zc, r
BELLY_BEVEL = [785, 950, -115, -112, 80];

// ---------------------------------------------------------------
//  БРИДЖ (hardtail, string-through, ход интонации +3..+5 мм)
// ---------------------------------------------------------------
PLATE_X0   = 668;  PLATE_X1 = 768;  PLATE_W = 46;  PLATE_T = 4;
SADDLE_X   = SCALE_LEN;    // линия контакта седел = мензура
SADDLE_X0  = 672;  SADDLE_X1 = 704;   // зона седел на пластине
STR_HOLE_X = 710;          // струнные отверстия в пластине
FER_X      = 717;          // феррулы на задней стороне
BR_SCREWS  = [[674,17.5],[674,-17.5],[756,17.5],[756,0],[756,-17.5]];

// ---------------------------------------------------------------
//  ЗВУКОСНИМАТЕЛИ (F-spaced, полюса 52 мм)
// ---------------------------------------------------------------
NP_X      = 522;           // центр некового хамбакера (у конца накладки)
BP_X      = 620;           // центр бриджевого хамбакера
HB_R_L    = 95;  HB_R_W = 49;  HB_R_D = 20.5; // полость: длина, ширина, глубина
HB_FRAME  = [91, 47, 6];   // плоская рамка 89x45 + запас
POLE_SP   = 10.4;          // шаг полюсов F-spacing (52/5)
POLE_SPR  = 52;            // размах полюсов
HB_SCREW  = [[-41,19],[41,19],[41,-19],[-41,-19]]; // винты рамки отн. центра

// ---------------------------------------------------------------
//  ЭЛЕКТРОНИКА - ПОЗИЦИИ
// ---------------------------------------------------------------
// Экран 2.8" IPS SPI 240x320: плата 70x50, активная 57.6x43.2, заподлицо
SCR_C     = [820, 0];
SCR_SZ    = [70, 50];
SCR_RESS  = [70.6, 50.6, 4.6];   // посадочное окно: длина, ширина, глубина
SCR_CH    = [795, 15];           // кабельный канал экрана (вертикальный)

// Отсек электроники сзади: контур повторяет bout (7 мм стенка), глубина
BAY_D = 24;
BAY_PTS = [
  [782,-134],[798,-152],[828,-153],[862,-147],[888,-142],[912,-114],
  [928,-98],[935,-74],[937,0],[935,80],[928,92],[912,110],[888,130],
  [862,135],[828,141],[798,137],[782,134]
];
module bay_2d() polygon(BAY_PTS);

// Пассив: ручки (long-shaft pots 38 мм), свитч, киллсвитч
POT_V     = [852, -92];     // volume 500k
POT_T     = [898, -70];     // tone 500k
TOG_POS   = [845, -142];    // 3-позиционный переключатель
KILL_POS  = [752, -122];    // аркадная кнопка d24 (киллсвитч)

// Джек 6.35 и USB-C - сквозь борт тычковой стороны
JACK_X    = 870;  JACK_Z = -15;  JACK_Y0 = -130;
USB_X     = 800;  USB_Z  = -24;  USB_Y0 = -134;

// Полость регуляторов (сзади, глубина 18)
CROUTE_PTS = [
  [740,-38],[740,-146],[800,-152],[860,-148],[905,-125],[930,-88],[930,-38]
];
CROUTE_D = 18;

// Кабельный канал звукосниматели -> отсек
WIRE_CHAN = [[500,-15,-15],[520,-30,-17],[600,-34,-19],[700,-34,-19],
             [785,-34,-19],[792,-22,-19]];

// Пластина грифа (neckplate) - на спине под пяткой
NPZ_C   = 435;   // центр по X
NPZ_SZ  = [64, 52];
NPZ_SCR = [[-24,19.5],[24,19.5],[24,-19.5],[-24,-19.5]]; // отн. центра

// Стрэплоки
SL_HORN = [[446,162,-15],[462,186,-15]];   // на верхнем роге
SL_BOT  = [[938,0,-21],[958,0,-21]];       // низ деки

// ---------------------------------------------------------------
//  ЦВЕТА
// ---------------------------------------------------------------
C_BODY   = [1.00, 0.58, 0.75];  // розовый глянец
C_MAPLE  = [0.90, 0.78, 0.55];
C_ROSE   = [0.28, 0.17, 0.11];
C_CHROME = [0.82, 0.84, 0.87];
C_BRASS  = [0.72, 0.58, 0.28];
C_BLACK  = [0.07, 0.07, 0.08];
C_CREAM  = [0.94, 0.90, 0.80];
C_WHITE  = [0.96, 0.96, 0.97];
C_STEEL  = [0.75, 0.77, 0.80];
C_PCB_G  = [0.02, 0.32, 0.14];
C_PCB_B  = [0.10, 0.24, 0.58];
C_PCB_P  = [0.34, 0.14, 0.44];
C_ACR    = [1.00, 0.62, 0.76, 0.92];  // розовый акрил (крышка/пикгард)
C_NICKEL = [0.80, 0.82, 0.86];

// ---------------------------------------------------------------
//  ХЕЛПЕРЫ
// ---------------------------------------------------------------
module rbox(sz, r=2) {                       // скругленный брус, z от 0
  linear_extrude(height = sz[2])
    offset(r = r)
      square([sz[0]-2*r, sz[1]-2*r], center = true);
}

module tube(p1, p2, r) {                     // цилиндр между точками
  $fn = 12;
  hull() {
    translate(p1) sphere(r);
    translate(p2) sphere(r);
  }
}

module tube_path(pts, r) {                   // цепочка сегментов
  for (i = [0 : len(pts)-2]) tube(pts[i], pts[i+1], r);
}

module hexnut(d, h) { cylinder(d = d, h = h, $fn = 6); }

// 2D-силуэт головы Hello Kitty (радиус "морды" = r)
module hk_head_2d(r) {
  union() {
    circle(r);
    for (s = [-1, 1])
      translate([s*0.72*r, 0.72*r]) circle(0.42*r);            // уши
    for (s = [-1, 1]) {
      translate([s*0.30*r, 0.02*r]) scale([0.08*r, 0.13*r]) circle(1); // глаза
      for (k = [-1, 0, 1])                                      // усы
        translate([s*0.92*r, k*0.10*r - 0.04*r])
          polygon([[0, -0.011*r], [s*0.50*r, -0.011*r],
                   [s*0.50*r, 0.011*r], [0, 0.011*r]]);
    }
    translate([0, -0.18*r]) scale([0.07*r, 0.05*r]) circle(1); // носик
  }
}

// 2D-бантик
module hk_bow_2d(r) {
  union() {
    circle(0.32*r);
    for (s = [-1, 1])
      polygon([[s*-1.6*r, -0.55*r], [s*-0.12*r, 0], [s*-1.6*r, 0.55*r]]);
  }
}

// =====================================================================
//  ДЕКА
// =====================================================================
module body_2d() {
  offset(r = RND_R) offset(r = -RND_R) polygon(BODY_PTS);
}

module body_blank() {
  union() {
    translate([0, 0, -BODY_T])
      linear_extrude(BODY_T - CHAMF) body_2d();
    hull() {  // скос верхней кромки
      translate([0, 0, -CHAMF]) linear_extrude(eps) body_2d();
      translate([0, 0, -eps])
        linear_extrude(eps) offset(r = -(CHAMF - 0.6)) body_2d();
    }
  }
}

module body() color(C_BODY) {
  difference() {
    body_blank();

    // --- карман грифа (открыт спереди, дно скруглено) ---
    translate([433, 0, -POCKET_D])
      linear_extrude(POCKET_D + 2)
        offset(r = 8) square([74, POCKET_W - 16], center = true);

    // --- полости хамбакеров ---
    for (cx = [NP_X, BP_X])
      translate([cx, 0, -HB_R_D])
        linear_extrude(HB_R_D + 1)
          offset(r = 5) square([HB_R_L - 10, HB_R_W - 10], center = true);

    // --- винты рамок хамбакеров ---
    for (cx = [NP_X, BP_X], s = HB_SCREW)
      translate([cx + s[0], s[1], -22]) cylinder(h = 23, d = 3.2);

    // --- посадочное окно экрана ---
    translate([SCR_C[0], SCR_C[1], -SCR_RESS[2]])
      linear_extrude(SCR_RESS[2] + 1)
        offset(r = 2) square([SCR_RESS[0] - 4, SCR_RESS[1] - 4], center = true);

    // --- вертикальный канал экрана -> отсек ---
    translate([SCR_CH[0], SCR_CH[1], -19.5]) cylinder(h = 15, d = 9);

    // --- задний отсек электроники + привалка крышки ---
    translate([0, 0, -BODY_T - 0.5])
      linear_extrude(BAY_D + 0.5) offset(r = 2) bay_2d();
    translate([0, 0, -BODY_T - 0.6])
      linear_extrude(3.2)
        difference() {
          offset(r = 6) bay_2d();
          offset(r = 2) bay_2d();
        }

    // --- полость регуляторов (сзади) ---
    translate([0, 0, -(CROUTE_D + 0.5)])
      linear_extrude(CROUTE_D + 1.1)
        offset(r = 6) polygon(CROUTE_PTS);

    // --- отверстия потенциометров/свитча/киллсвитча насквозь ---
    for (p = [POT_V, POT_T])
      translate([p[0], p[1], -(CROUTE_D + 0.6)]) cylinder(h = CROUTE_D + 1.7, d = 10.5);
    translate([TOG_POS[0], TOG_POS[1], -(CROUTE_D + 0.6)]) cylinder(h = CROUTE_D + 1.7, d = 7.5);
    translate([KILL_POS[0], KILL_POS[1], -(CROUTE_D + 0.6)]) cylinder(h = CROUTE_D + 1.7, d = 24.5);

    // --- джек: сквозной канал по Y ---
    translate([JACK_X, JACK_Y0, JACK_Z]) rotate([90, 0, 0]) cylinder(h = 50, d = 9.6);
    // --- USB-C: сквозной паз по Y ---
    translate([USB_X, USB_Y0, USB_Z - 3.2]) cube([9.6, 46, 6.4]);

    // --- струнные каналы насквозь + посадки феррул ---
    for (i = [0:5]) {
      tube([710, br_y(i), 5], [717, br_y(i), -BODY_T - 3], 2.4);
      translate([FER_X, br_y(i), -BODY_T - 0.6]) cylinder(h = 6, d = 8.5);
    }

    // --- винты бриджа ---
    for (s = BR_SCREWS)
      translate([s[0], s[1], -6]) cylinder(h = 7, d = 3.8);

    // --- каналы винтов пластины грифа (со спины) ---
    for (s = NPZ_SCR)
      translate([NPZ_C + s[0], s[1], -BODY_T - 0.6]) cylinder(h = 30.6, d = 3.6);

    // --- кабельный канал звукосниматели -> отсек ---
    tube_path(WIRE_CHAN, 3.6);

    // --- скос под правую руку и под живот ---
    translate([ARM_BEVEL[0], ARM_BEVEL[2], ARM_BEVEL[3]])
      rotate([0, 90, 0]) cylinder(h = ARM_BEVEL[1] - ARM_BEVEL[0], r = ARM_BEVEL[4]);
    translate([BELLY_BEVEL[0], BELLY_BEVEL[2], BELLY_BEVEL[3]])
      rotate([0, 90, 0]) cylinder(h = BELLY_BEVEL[1] - BELLY_BEVEL[0], r = BELLY_BEVEL[4]);

    // --- пилоты стрэплоков ---
    tube([SL_HORN[0][0], SL_HORN[0][1], SL_HORN[0][2]],
         [SL_HORN[1][0] - 6, SL_HORN[1][1] + 6, SL_HORN[1][2]], 1.6);
    tube([SL_BOT[1][0] - 6, 0, SL_BOT[0][2]], [SL_BOT[0][0], 0, SL_BOT[0][2]], 1.6);
  }
}

// =====================================================================
//  ГРИФ
// =====================================================================
function fb_w(x) = NUT_W + (FB_HEEL_W - NUT_W) * min(x, FB_LEN) / FB_LEN;

module neck_shaft() color(C_MAPLE) {
  sw0 = fb_w(0) - 1.5;
  sw1 = fb_w(HEEL_X0) - 1.5;
  intersection() {
    linear_extrude(80, center = true)                  // призма по XY (ширина)
      polygon([[0, -sw0], [0, sw0], [HEEL_X0, sw1], [HEEL_X0, -sw1]]);
    rotate([90, 0, 0])                                 // призма по XZ (толщина)
      linear_extrude(80, center = true)
        polygon([[0, FB_TOP_Z - FB_T - SHAFT_T_NUT],
                 [HEEL_X0, FB_TOP_Z - FB_T - HEEL_T - 0.3],
                 [HEEL_X0, FB_TOP_Z - FB_T + 0.3],
                 [0, FB_TOP_Z - FB_T + 0.3]]);
  }
}

module neck_heel() color(C_MAPLE)
  translate([(HEEL_X0 + HEEL_X1)/2, 0, FB_TOP_Z - FB_T - HEEL_T - 0.3])
    linear_extrude(HEEL_T + 0.4)
      offset(r = 10) square([HEEL_X1 - HEEL_X0 - 20, HEEL_W - 20], center = true);

module fretboard() {
  intersection() {
    color(C_ROSE)
      translate([0, 0, FB_TOP_Z - FB_T])
        linear_extrude(FB_T)
          polygon([[0, -NUT_W/2], [0, NUT_W/2],
                   [FB_LEN, FB_HEEL_W/2], [FB_LEN, -FB_HEEL_W/2]]);
    color(C_ROSE)
      translate([-60, 0, FB_TOP_Z - FB_R])
        rotate([0, 90, 0]) cylinder(h = FB_LEN + 120, r = FB_R, $fn = 96);
  }
}

module frets() color(C_NICKEL)
  for (n = [1 : FRET_COUNT]) {
    x = fret_x(n);
    w = fb_w(x) + 1;
    translate([x, 0, FB_TOP_Z - 1.4]) cube([0.7, w, 2.8], center = true);   // паз
    translate([x, 0, FB_TOP_Z - 0.6]) cube([1.0, w, 2.2], center = true);   // шейка
    translate([x, 0, FB_TOP_Z + FRET_H - FRET_T/2])                          // корона
      rotate([90, 0, 0]) cylinder(h = w, d = FRET_T, center = true, $fn = 24);
  }

module side_dots() color(C_WHITE)
  for (n = [3, 5, 7, 9, 15, 17, 19, 21]) {
    xm = (fret_x(n-1) + fret_x(n)) / 2;
    for (s = [-1, 1])
      translate([xm, s*(fb_w(xm)/2 - 0.4), 11.5])
        rotate([90, 0, 0]) cylinder(h = 2.6, d = 2.6, center = true);
  }

module side_dots12() color(C_WHITE)
  for (n = [12, 24], dx = [-3.2, 3.2]) {
    xm = (fret_x(n-1) + fret_x(n)) / 2;
    for (s = [-1, 1])
      translate([xm + dx, s*(fb_w(xm)/2 - 0.4), 11.5])
        rotate([90, 0, 0]) cylinder(h = 2.6, d = 2.6, center = true);
  }

module face_dots() color(C_WHITE)
  for (n = [5, 7, 9, 15, 17, 19, 21]) {
    xm = (fret_x(n-1) + fret_x(n)) / 2;
    translate([xm, 0, FB_TOP_Z - 0.1]) cylinder(h = 0.45, d = 4.5);
  }

module bow_inlay_12() color(C_WHITE)
  translate([(fret_x(11) + fret_x(12))/2, 0, FB_TOP_Z - 0.1])
    linear_extrude(0.5) hk_bow_2d(7);

// порожек: блок от X=-1.6 до 1.6 с прорезями под каждую струну
module nut_solid() {
  color(C_CREAM)
  difference() {
    translate([-1.6, -NUT_W/2, FB_TOP_Z - 1]) cube([3.2, NUT_W, 4.8]);
    for (i = [0:5])
      translate([-2, nut_y(i) - (STR_D[i] + 0.4)/2, STR_Z_NUT - STR_D[i]/2 - 0.15])
        cube([3.4, STR_D[i] + 0.4, 6]);
  }
}

module truss_rod() {
  color(C_STEEL) translate([-8, 0, 0]) rotate([0, 90, 0]) cylinder(h = 470, d = 6.35);
  color(C_STEEL) tube([-16, 0, 9.5], [4, 0, 1.2], 3.2);   // изгиб к колесу
}

module neck() {
  neck_shaft();
  neck_heel();
  fretboard();
  frets();
  side_dots();
  side_dots12();
  face_dots();
  bow_inlay_12();
  nut_solid();
  truss_rod();
}

// =====================================================================
//  ГОЛОВА (пэдл 13 град, контур 3+3, паз анкера)
// =====================================================================
module hs_xform() {
  translate([0, 0, FB_TOP_Z]) rotate([0, -HS_ANG, 0]) translate([0, 0, -FB_TOP_Z]) children();
}

module headstock() {
  hs_xform() {
    color(C_MAPLE)
    difference() {
      translate([0, 0, -7])
        linear_extrude(HS_T)
          offset(r = 6) translate([-HS_LEN/2, 0]) square([HS_LEN - 12, HS_W - 12], center = true);
      // колковые отверстия d10
      for (px = HS_HOLE_X, sy = [-1, 1])
        translate([px, sy*HS_HOLE_Y, -8]) cylinder(h = 30, d = HS_HOLE_D);
      // паз анкера с доступом сверху
      translate([-31, -4.75, 1]) cube([22, 9.5, 14]);
      // контур 3+3: гравировка или полный вырез
      if (cut_head_profile)
        translate([0, 0, -20]) linear_extrude(40) polygon(ESP_PTS);
      else
        translate([0, 0, 13.1])
          linear_extrude(1.0)
            difference() {
              offset(r = 0.9) polygon(ESP_PTS);
              polygon(ESP_PTS);
            }
    }
    // колесо анкера (шестигранник в пазу)
    color(C_CHROME) translate([-20, 0, 11]) cylinder(h = 5, d = 9.5, $fn = 6);
  }
}

// =====================================================================
//  ЛОКОВЫЕ КОЛКИ Guyker 3L+3R (посадка d10)
// =====================================================================
module tuner(px, sy) {
  hs_xform() {
    py = sy * HS_HOLE_Y;
    color(C_CHROME) translate([px, py, -19.3]) rbox([15, 17, 12.3], r = 2); // корпус
    color(C_CHROME) tube([px - 2, py, -13], [px - 30, py, -13], 4.5);      // крыло
    color(C_CHROME) translate([px, py, 5])   cylinder(h = 25, d = 6);      // шток
    color(C_CHROME) translate([px, py, 13.5]) cylinder(h = 2.5, d = 11.5); // воротник
    color(C_STEEL)  translate([px, py, 28])  cylinder(h = 3.5, d = 5, $fn = 6); // зажим
  }
}

// =====================================================================
//  БРИДЖ hardtail (string-through)
// =====================================================================
module bridge() {
  // базовая пластина со струнными отверстиями (утоплена в деку на 0.05)
  color(C_CHROME)
    translate([(PLATE_X0 + PLATE_X1)/2, 0, -0.3])
      linear_extrude(PLATE_T + 0.3)
        difference() {
          offset(r = 4) square([PLATE_X1 - PLATE_X0 - 8, PLATE_W - 8], center = true);
          for (i = [0:5])
            translate([STR_HOLE_X - (PLATE_X0 + PLATE_X1)/2, br_y(i)]) circle(d = 4.2);
        }
  // зенкованные крепежные винты (5 шт)
  color(C_STEEL)
    for (s = BR_SCREWS)
      translate([s[0], s[1], PLATE_T - 2]) cylinder(h = 2.1, d = 7);
  // 6 седел: паз контакта на линии мензуры, винты интонации и высоты
  for (i = [0:5]) {
    y = br_y(i);
    color(C_CHROME)
      translate([(SADDLE_X0 + SADDLE_X1)/2, y, PLATE_T - 0.1])
        linear_extrude(20.2 - PLATE_T + 0.1)
          difference() {
            square([SADDLE_X1 - SADDLE_X0, 12.5], center = true);
            translate([SADDLE_X - (SADDLE_X0 + SADDLE_X1)/2, 0])
              square([3, 14], center = true);
          }
    color(C_STEEL) {
      translate([SADDLE_X1 + 3, y, PLATE_T + 5]) rotate([0, 90, 0]) cylinder(h = 7, d = 3);
      translate([SADDLE_X1 + 9, y, PLATE_T + 5]) cylinder(h = 2.5, d = 5.5);
      for (s = [-1, 1])
        translate([SADDLE_X1 - 6, y + s*5.4, PLATE_T + 2]) cylinder(h = 9, d = 2.2);
    }
  }
}

module ferrules() color(C_BRASS)
  for (i = [0:5])
    translate([FER_X, br_y(i), -35])
      difference() {
        cylinder(h = 9, d = 8);
        translate([0, 0, -0.5]) cylinder(h = 10, d = 4.2);
      }

// =====================================================================
//  ХАМБАКЕРЫ (плоская рамка 89x45, F-spacing 52 мм)
// =====================================================================
module humbucker(cx) {
  // рамка с 4 угловыми отверстиями и винтами (утоплена в деку на 0.05)
  color(C_CREAM)
    translate([cx, 0, -0.3])
      difference() {
        linear_extrude(HB_FRAME[2])
          offset(r = 3) square([HB_FRAME[0] - 6, HB_FRAME[1] - 6], center = true);
        translate([0, 0, -1]) linear_extrude(HB_FRAME[2] + 2)
          offset(r = 3) square([HB_FRAME[0] - 22, HB_FRAME[1] - 22], center = true);
      }
  color(C_STEEL)
    for (s = HB_SCREW) {
      translate([cx + s[0], s[1], -20]) cylinder(h = 25, d = 2.8);
      translate([cx + s[0], s[1], HB_FRAME[2] - 0.6]) cylinder(h = 1.4, d = 5.5);
    }
  // латунная станина с ушками
  color(C_BRASS) {
    translate([cx, 0, 1]) rbox([84, 40, 1.6], r = 3);
    for (s = [-1, 1]) translate([cx + s*33, s*21.5, 1]) rbox([14, 7, 1.6], r = 2);
  }
  // керамический магнит-брусок
  color(C_BLACK) translate([cx, 0, 0.8]) rbox([24, 20, 4], r = 1);
  // две катушки: винтовая (шурупы) и со стержнями
  for (row = [-1, 1]) {
    bx = cx + row*10;
    color(C_BLACK) translate([bx, 0, 0.5]) rbox([16, 74, 5.5], r = 3);
    for (j = [0:5]) {
      py = POLE_SPR/2 - POLE_SP*j;
      if (row < 0) {   // ряд шурупов под шлиц
        color(C_NICKEL) translate([bx, py, 5.0]) cylinder(h = 1.8, d = 5.2, $fn = 24);
        color(C_BLACK)  translate([bx, py, 6.2]) cube([1.4, 4.6, 0.9], center = true);
      } else {         // ряд стержней
        color(C_NICKEL) translate([bx, py, 5.0]) cylinder(h = 1.8, d = 4.6, $fn = 24);
      }
    }
  }
}

// =====================================================================
//  ПЛАСТИНА ГРИФА (изогнутая, с вырезом) + прокладка + винты
// =====================================================================
module plate_2d() {
  difference() {
    offset(r = 6) square([NPZ_SZ[0] - 12, NPZ_SZ[1] - 12], center = true);
    translate([-NPZ_SZ[0]/2 + 4, 0]) circle(d = 26);   // полукруглый вырез спереди
  }
}

module neckplate() {
  color(C_WHITE)  translate([NPZ_C, 0, -BODY_T - 1.3]) linear_extrude(1.6) plate_2d();
  color(C_CHROME) translate([NPZ_C, 0, -BODY_T - 3.9]) linear_extrude(2.75) plate_2d();
  color(C_STEEL)
    for (s = NPZ_SCR) {
      translate([NPZ_C + s[0], s[1], -BODY_T - 6.2]) cylinder(h = 2.8, d = 7.5);
      translate([NPZ_C + s[0], s[1], -BODY_T - 4.0]) cylinder(h = 30, d = 3.5);
    }
}

// =====================================================================
//  ПАССИВНАЯ ЭЛЕКТРОНИКА И ФУРНИТУРА
// =====================================================================
module knob(p) {
  color(C_CHROME) {
    translate([p[0], p[1], -12]) cylinder(h = 16.1, d = 6);      // вал к pot
    translate([p[0], p[1], -23]) cylinder(h = 12, d = 16.5);     // корпус pot
    translate([p[0], p[1], 3.9]) cylinder(h = 1.6, d = 28);      // юбка
    translate([p[0], p[1], 5.4]) cylinder(h = 9.7, d = 26, $fn = 64); // тело
    translate([p[0], p[1], 15])  scale([1, 1, 0.45]) sphere(d = 26);  // купол
  }
  color(C_BLACK)
    translate([p[0], p[1], 5.4])
      for (a = [0, 90, 180, 270])
        rotate([0, 0, a]) translate([12.4, -0.8, 0]) cube([1.2, 1.6, 9.7]);
}

module toggle_switch() {
  p = TOG_POS;
  color(C_CHROME) {
    translate([p[0], p[1], -0.3]) cylinder(h = 2.1, d = 13);
    translate([p[0], p[1], -23])   cylinder(h = 13, d = 12.5);
    translate([p[0], p[1], -10])   cylinder(h = 6,  d = 5.5);
    tube([p[0], p[1], -4.1], [p[0], p[1] - 9, 7], 2.8);
    translate([p[0], p[1] - 9, 7]) sphere(3.5);
  }
}

module killswitch() {
  p = KILL_POS;
  color(C_ACR) {
    translate([p[0], p[1], -0.3]) cylinder(h = 2.85, d = 28);
    translate([p[0], p[1], 2.45])  cylinder(h = 7.1, d = 21);
  }
  color(C_BLACK) {
    translate([p[0], p[1], -23.9]) cylinder(h = 24, d = 23.8);
    translate([p[0], p[1] - 17, -19]) rbox([12, 20, 10], r = 1);  // микрик
  }
}

module jack_635() {
  color(C_CHROME) {
    translate([JACK_X, JACK_Y0, JACK_Z]) rotate([90, 0, 0]) cylinder(h = 40, d = 9.5);
    translate([JACK_X, JACK_Y0 - 40, JACK_Z]) rotate([90, 0, 0]) cylinder(h = 7, d = 3.2);
    translate([JACK_X, JACK_Y0 - 8, JACK_Z])  rotate([90, 0, 0]) hexnut(10, 4.5);
    translate([JACK_X, JACK_Y0 - 13, JACK_Z]) rotate([90, 0, 0]) cylinder(h = 1.4, d = 12);
  }
}

module straplocks() {
  color(C_CHROME) {
    tube(SL_HORN[0], SL_HORN[1], 4.6);
    tube(SL_HORN[1], [SL_HORN[1][0] - 3.5, SL_HORN[1][1] + 3.8, SL_HORN[1][2]], 8.5);
    tube(SL_BOT[0], SL_BOT[1], 4.6);
    tube(SL_BOT[1], [SL_BOT[1][0] + 3.5, SL_BOT[1][1], SL_BOT[1][2]], 8.5);
  }
}

// =====================================================================
//  КИБЕР-ЭЛЕКТРОНИКА
// =====================================================================
module screen_module() {
  translate([SCR_C[0], SCR_C[1], -SCR_RESS[2] + 0.2]) {
    color(C_PCB_G) rbox([SCR_SZ[0], SCR_SZ[1], 1.6], r = 2);            // плата
    translate([0, 0, 1.5]) color(C_BLACK) difference() {                 // рамка
      rbox([SCR_SZ[0], SCR_SZ[1], 2.8], r = 2);
      translate([0, 0, -0.5]) rbox([59.6, 45.2, 4], r = 1);
    }
    translate([0, 0, 1.5]) color([0.10, 0.10, 0.12])                     // стекло
      rbox([57.6, 43.2, 2.8], r = 1);
    // интерфейс Hello Kitty на дисплее
    translate([0, 0, 4.3]) {
      color(C_BODY) cube([57.6, 43.2, 0.15], center = true);
      translate([-2, -6, 0.09]) {
        color(C_WHITE) {
          cylinder(h = 0.12, r = 13, $fn = 48);                          // морда
          for (s = [-1, 1])
            translate([s*9.4, 9.4, 0]) cylinder(h = 0.12, r = 4.7);      // уши
          for (s = [-1, 1])                                              // усы
            translate([s*17.5 + s*3.25, -1, 0])
              cube([6.5, 0.5, 0.12], center = true);
        }
        color(C_BLACK) for (s = [-1, 1])
          translate([s*3.9, -0.6, 0]) scale([0.5, 0.8, 1]) cylinder(h = 0.14, d = 4.4);
        color([0.95, 0.85, 0.30])
          translate([0, -2.4, 0]) scale([1.3, 0.8, 1]) cylinder(h = 0.13, d = 3.6);
        color([0.85, 0.10, 0.15])
          translate([14, 11, 0]) linear_extrude(0.14) hk_bow_2d(5);
        color(C_WHITE) for (yy = [-19.5, -16])
          translate([-2, yy, 0]) cube([36, 2.6, 0.12], center = true);
        color(C_WHITE)
          translate([0, 18.5, 0]) cube([46, 2.6, 0.12], center = true);
      }
    }
  }
}

module esp32_s3() {
  translate([790, -68, -41]) {
    color(C_PCB_G) rbox([101.5, 25.4, 1.6], r = 1.5);
    color([0.06, 0.22, 0.10]) translate([78, 0, 1.55]) rbox([23.5, 25.4, 0.2], r = 1); // антенна
    color(C_CHROME) {
      translate([36, 0, 1.5]) rbox([16, 17, 2.7], r = 2);               // экран SoC
      for (yy = [4.2, 14.1])
        translate([-1, yy, 0.5]) rbox([9, 7.3, 3.4], r = 1.2);          // 2x USB-C
    }
    color([0.15, 0.15, 0.15])
      for (yy = [7, 16]) translate([93, yy, 1.55]) rbox([3.5, 3.5, 2.05], r = 0.8);
    color([0.85, 0.68, 0.25])
      for (r = [1.6, 23.9], k = [0:19])
        translate([13 + 2.54*k, r, 1.5]) cylinder(h = 5.1, d = 1.1, $fn = 10);
  }
}

module pcm5102() {
  translate([790, -20, -41]) {
    color(C_PCB_P) rbox([35, 22, 1.6], r = 1.5);
    color(C_BLACK) translate([13, 5, 1.55]) rbox([10, 10, 1.8], r = 1);
    color(C_BLACK) translate([24, 22, 0.8]) rotate([90, 0, 0]) cylinder(h = 14, d = 11);
    color([0.85, 0.68, 0.25]) for (k = [0:7])
      translate([3 + 2.54*k, 0.5, 1.5]) cylinder(h = 5.1, d = 1.1, $fn = 10);
    color([0.9, 0.1, 0.1]) translate([30, 3, 1.55]) cube([1.6, 1.2, 0.8]);
  }
}

module sd_module() {
  translate([790, 20, -41]) {
    color(C_PCB_G) rbox([30, 22, 1.6], r = 1.5);
    color(C_CHROME) translate([7, 7, 1.55]) rbox([16, 14, 2], r = 1);
    color(C_BLACK) translate([9.5, 20, 1.4]) rbox([11, 15, 1.4], r = 0.8); // microSD
    color([0.85, 0.68, 0.25]) for (k = [0:5])
      translate([2 + 2.54*k, 0.5, 1.5]) cylinder(h = 5.1, d = 1.1, $fn = 10);
  }
}

module mpu6050() {
  translate([835, 26, -41]) {
    color(C_PCB_B) rbox([21, 16, 1.6], r = 1.2);
    color(C_BLACK) translate([8, 5, 1.55]) rbox([4.5, 4.5, 1.1], r = 0.5);
    color([0.85, 0.68, 0.25]) for (k = [0:7])
      translate([2 + 2.1*k, 0.3, 1.5]) cylinder(h = 5.1, d = 1.0, $fn = 10);
  }
}

module battery_18650() {
  // холдер 1x18650 (77x23x23) + ячейка
  translate([795, -138, -BODY_T - 0.05]) {
    color(C_BLACK) difference() {
      rbox([77, 23, 23], r = 2);
      translate([4, 3, 3]) rbox([69, 17, 19], r = 1);
    }
    color(C_STEEL) translate([38.5, 11.5, 11.5]) rotate([0, 90, 0])
      cylinder(h = 66, d = 18.4, center = true);
    color(C_BRASS) translate([74, 11.5, 11.5]) cylinder(h = 3.5, d = 8);
  }
}

module tp4056() {
  // вертикально у борта отсека, USB-C наружу через паз
  translate([787, -131, -32.5]) {
    color(C_PCB_B) rbox([26, 1.6, 17], r = 1);
    color(C_CHROME) translate([8.5, -4, 3.15]) rbox([9, 4, 7.3], r = 1);
    color([0.85, 0.68, 0.25]) for (k = [0:7])
      translate([3 + 2.54*k, 2.6, 2]) cylinder(h = 4, d = 1.0, $fn = 10);
  }
}

module back_cover() {
  color(C_ACR)
  difference() {
    translate([0, 0, -BODY_T - 3.06])
      linear_extrude(3.1) offset(r = 3) bay_2d();
    translate([858, 10, -BODY_T - 4.3])
      linear_extrude(1.4)
        difference() { offset(r = 1.4) hk_head_2d(42); hk_head_2d(42); }
  }
  color(C_CHROME)
    for (p = [[798,118],[798,-118],[830,136],[830,-146],
              [862,128],[862,-100],[914,92],[914,-92]])
      translate([p[0], p[1], -BODY_T - 5.4]) cylinder(h = 2.6, d = 6.5);
}

// =====================================================================
//  ПРОВОДА (жгуты в каналах)
// =====================================================================
module wires() {
  chan  = WIRE_CHAN;
  chan2 = [ for (p = chan) [p[0] + 3, p[1] + 2, p[2]] ];
  // звукосниматели -> общий канал
  color(C_BLACK) tube_path([ [NP_X, -18, -8],  [520, -26, -14] ], 1.4);
  color(C_BLACK) tube_path([ [BP_X, -18, -8],  [590, -30, -16] ], 1.4);
  color(C_BLACK) tube_path(chan, 1.4);
  color(C_WHITE) tube_path(chan2, 1.4);
  // экран -> ESP32 (шлейф из 2 жил через вертикальный канал)
  color([0.6, 0.6, 0.62])
    tube_path([[795, 12, -4], [795, 15, -12], [793, 20, -17], [792, -40, -36]], 1.6);
  color([0.6, 0.6, 0.62])
    tube_path([[798, 12, -4], [798, 16, -12], [796, 22, -17], [796, -40, -36]], 1.6);
  // ESP32 -> PCM5102 (шина I2S, 3 жилы)
  for (k = [0:2])
    color([0.8, 0.3 + 0.2*k, 0.2])
      tube_path([[792 + 3*k, -45, -36], [792 + 3*k, -30, -38], [798, -14, -39]], 1.1);
  // ЦАП -> джек
  color([0.2, 0.6, 0.3])
    tube_path([[818, -6, -39], [845, -55, -30], [862, -100, -20], [868, -136, JACK_Z]], 1.5);
  // АКБ -> TP4056
  color([0.85, 0.15, 0.15]) tube_path([[868, -126, -30], [845, -132, -26], [812, -132, -22]], 1.2);
  color([0.15, 0.15, 0.15]) tube_path([[868, -122, -30], [845, -129, -26], [812, -130, -22]], 1.2);
  // TP4056 -> ESP32 (питание)
  color([0.8, 0.2, 0.2])    tube_path([[795, -128, -18], [795, -95, -16], [793, -60, -37]], 1.2);
  color([0.15, 0.15, 0.15]) tube_path([[799, -128, -18], [799, -95, -16], [798, -60, -37]], 1.2);
}

// =====================================================================
//  ПИКГАРД (опция)
// =====================================================================
module pickguard() {
  color(C_ACR)
  difference() {
    translate([0, 0, 0]) linear_extrude(1.6) {
      union() {
        for (s = [-1, 1])                                       // полосы у грифа
          translate([452.5, s*41]) offset(r = 6) square([155, 22], center = true);
        translate([649.5, 0]) offset(r = 8) square([251, 116], center = true);
      }
    }
    translate([521, 0, -1]) cube([102, 51, 4], center = true);   // окно некового HB
    translate([707, 0, -1]) cube([106, 49, 4], center = true);   // окно бриджа
    for (p = [[385, 44], [385, -44], [520, 44], [520, -44],
              [600, 50], [600, -50], [766, 50], [766, -50]])
      translate([p[0], p[1], -1]) cylinder(h = 4, d = 2.8);
  }
  color(C_STEEL)
    for (p = [[385, 44], [385, -44], [520, 44], [520, -44],
              [600, 50], [600, -50], [766, 50], [766, -50]])
      translate([p[0], p[1], 1.2]) cylinder(h = 1.6, d = 5.2);
}

// =====================================================================
//  СТРУНЫ
// =====================================================================
function hs_global(p) =
  let(v = [p[0], p[1], p[2] - FB_TOP_Z], a = -HS_ANG)
  [ v[0]*cos(a) + v[2]*sin(a),
    v[1],
   -v[0]*sin(a) + v[2]*cos(a) + FB_TOP_Z ];

module strings() {
  for (i = [0:5]) {
    px = i < 3 ? HS_HOLE_X[i] : HS_HOLE_X[5 - i];
    py = (i < 3 ? 1 : -1) * HS_HOLE_Y;
    r  = STR_D[i] / 2;
    path = [
      hs_global([px, py, 29]),                 // шток колка (обмотка)
      [0.2, nut_y(i), STR_Z_NUT],              // прорезь порожка
      [SADDLE_X + 0.2, br_y(i), 20.2],         // паз седла
      [STR_HOLE_X, br_y(i), 6],                // отверстие в пластине
      [FER_X, br_y(i), -BODY_T - 1]            // феррула
    ];
    color(C_STEEL) tube_path(path, r);
  }
}

// =====================================================================
//  ДЕКОР: белый силуэт Hello Kitty с бантиком на верхней деке
// =====================================================================
module body_inlay() {
  color(C_WHITE) translate([640, 95, -0.3]) linear_extrude(0.8) hk_head_2d(34);
  color(C_WHITE) translate([676, 126, -0.3]) linear_extrude(0.8) hk_bow_2d(16);
}

// =====================================================================
//  СБОРКА
// =====================================================================
if (show_body)      { body(); body_inlay(); }
if (show_neck)      neck();
if (show_headstock) headstock();
if (show_tuners)
  for (px = HS_HOLE_X, sy = [-1, 1]) tuner(px, sy);
if (show_bridge)    bridge();
if (show_ferrules)  ferrules();
if (show_pickups)   { humbucker(NP_X); humbucker(BP_X); }
if (show_neckplate) neckplate();
if (show_passive)   {
  knob(POT_V); knob(POT_T);
  toggle_switch(); killswitch(); jack_635(); straplocks();
}
if (show_cyber)     {
  screen_module(); esp32_s3(); pcm5102(); sd_module();
  mpu6050(); battery_18650(); tp4056();
}
if (show_cover)     back_cover();
if (show_wires)     wires();
if (show_pickguard) pickguard();
if (show_strings)   strings();

// ---------------------------------------------------------------
//  Контроль размеров
// ---------------------------------------------------------------
echo(str("[CHECK] Лад 24: X = ", fret_x(FRET_COUNT), " мм (эталон 514.35)"));
echo(str("[CHECK] Лад 12: X = ", fret_x(12), " мм (эталон 342.90)"));
echo(str("[CHECK] Мензура = ", SCALE_LEN, " мм; контакт седел X = ", SADDLE_X,
         "; ход интонации +3..+5 мм (седла ", SADDLE_X0, "..", SADDLE_X1, ")"));
echo(str("[CHECK] Размах струн у бриджа = ", BR_SPREAD, " мм (шаг ", STR_SP_BR, ")"));
echo(str("[CHECK] Размах струн у порожка = ", NUT_SPREAD, " мм; ширина порожка ", NUT_W));
