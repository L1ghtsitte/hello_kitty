// =========================================================
// КАСТОМ БАРИТОН LTD MHB-400 "HELLO KITTY CYBERPUNK" (1:1)
// Единицы измерения: МИЛЛИМЕТРЫ
// =========================================================

$fn = 60; // Сглаживание окружностей

// --- 1. ВКЛЮЧЕНИЕ / ОТКЛЮЧЕНИЕ ДЕТАЛЕЙ (true / false) ---
show_body        = true;  // Деревянный корпус (с вырезами и отсеками)
show_neck        = true;  // Баритон-гриф 27" (686 мм) + голова 3+3
show_bridge      = true;  // Бридж Wilkinson WOF01
show_pickups     = true;  // Два хамбакера (Б117А) в рамках
show_screen      = true;  // Сенсорный экран 2.8" IPS
show_electronics = true;  // Внутрянка: ESP32-S3, PCM5102A, АКБ 18650
show_controls    = true;  // Потенциометры, тумблер, киллсвитч, джек
show_strings     = true;  // 6 струн (для проверки центровки)

// --- 2. ГЛАВНЫЕ РАЗМЕРЫ (ПОДГОНИ ПОД РЕАЛЬНЫЙ ГРИФ) ---
scale_length   = 685.8; // Мензура 27 дюймов = 685.8 мм
body_thickness = 42.0;  // Толщина доски корпуса
neck_heel_w    = 56.0;  // Ширина пятки грифа
neck_heel_l    = 75.0;  // Длина пятки в корпусе
neck_pocket_d  = 17.0;  // Глубина кармана под гриф

// Координаты (X = 0 — это линия верхнего порожка!)
nut_x          = 0;
bridge_x       = scale_length; // 685.8 мм от порожка
body_start_x   = 475.0;        // Где начинается корпус (район 19-20 лада)
bridge_pu_x    = bridge_x - 38.0; // Центр бриджевого датчика
neck_pu_x      = body_start_x + neck_heel_l + 28.0; // Центр некового датчика

// Позиция экрана 2.8" и крутилок (можешь двигать!)
screen_x       = bridge_x + 48.0;
screen_y       = -58.0;
killswitch_x   = bridge_x - 10.0;
killswitch_y   = -75.0;

// =========================================================
// СБОРКА ВСЕХ МОДУЛЕЙ
// =========================================================

if (show_body)        color("HotPink")      module_body();
if (show_neck)        color("BurlyWood")    module_neck();
if (show_bridge)      color("Silver")       module_bridge();
if (show_pickups)     color("DimGray")      module_pickups();
if (show_screen)      color("DodgerBlue")   module_screen();
if (show_electronics) color("LimeGreen")    module_electronics();
if (show_controls)    color("Black")        module_controls();
if (show_strings)     color("LightGray")    module_strings();

// =========================================================
// ОПИСАНИЕ КАЖДОЙ ДЕТАЛИ (МОЖНО РЕДАКТИРОВАТЬ ОТДЕЛЬНО)
// =========================================================

// 1. КОРПУС (ФОРМА SUPERSTRAT / LTD HORIZON) + ВСЕ ФРЕЗЕРОВКИ
module module_body() {
    difference() {
        // Внешний контур корпуса
        translate([body_start_x, 0, 0])
        linear_extrude(height = body_thickness)
        hull_body_shape();

        // Карман под гриф
        translate([body_start_x - 1, -neck_heel_w/2, body_thickness - neck_pocket_d])
        cube([neck_heel_l + 1, neck_heel_w, neck_pocket_d + 1]);

        // Паз под бриджевый хамбакер
        translate([bridge_pu_x - 19, -35.5, body_thickness - 22])
        cube([38, 71, 23]);

        // Паз под нековый хамбакер
        translate([neck_pu_x - 19, -35.5, body_thickness - 22])
        cube([38, 71, 23]);

        // Ниша под сенсорный экран 2.8" (размер платы ~50x86 мм)
        translate([screen_x - 25, screen_y - 43, body_thickness - 12])
        cube([50, 86, 13]);

        // Задний отсек под ESP32-S3, PCM5102A и АКБ 18650 (глубина 30 мм)
        translate([bridge_x - 30, -105, -1])
        cube([125, 130, 31]);

        // Канал для проводов от датчиков в отсек электроники
        translate([neck_pu_x, -15, 18])
        cube([bridge_x - neck_pu_x + 20, 14, 14]);
        
        // Отверстие в торце под джек 6.3 мм и Type-C
        translate([body_start_x + 280, -145, body_thickness/2])
        rotate([-90, 0, 0]) cylinder(h = 40, d = 12);
    }
}

// Геометрия силуэта корпуса
module hull_body_shape() {
    union() {
        // Основная дека
        hull() {
            translate([130, 0]) scale([1.35, 1.0]) circle(d = 320);
            translate([270, 0]) scale([1.1, 1.0])  circle(d = 310);
        }
        // Верхний рог (удлиненный для баланса баритона)
        hull() {
            translate([80, 65]) circle(d = 65);
            translate([-25, 110]) circle(d = 32);
        }
        // Нижний рог (вырез для доступа к 24 ладу)
        hull() {
            translate([95, -60]) circle(d = 55);
            translate([15, -95]) circle(d = 28);
        }
    }
}

// 2. БАРИТОН-ГРИФ 27" (685.8 ММ) + ГОЛОВА 3+3
module module_neck() {
    z_base = body_thickness - neck_pocket_d;
    // Пятка и шейка грифа
    translate([0, 0, z_base]) {
        // Пятка
        translate([body_start_x, -neck_heel_w/2, 0])
        cube([neck_heel_l, neck_heel_w, neck_pocket_d]);
        
        // Шейка грифа (трапеция от 42 мм у порожка до 56 мм у пятки)
        linear_extrude(height = neck_pocket_d)
        polygon([
            [0, -21], [body_start_x, -neck_heel_w/2],
            [body_start_x, neck_heel_w/2], [0, 21]
        ]);
        
        // Накладка грифа (24 лада, длина ~512 мм)
        color("SaddleBrown")
        translate([0, 0, neck_pocket_d])
        linear_extrude(height = 6)
        polygon([
            [0, -21], [512, -28.5],
            [512, 28.5], [0, 21]
        ]);

        // Голова грифа 3+3 (наклон 13 градусов)
        translate([0, 0, neck_pocket_d - 2])
        rotate([0, -13, 0])
        translate([-165, -42, -13])
        cube([165, 84, 15]);
    }
}

// 3. ФИКСИРОВАННЫЙ БРИДЖ WILKINSON WOF01 (ШАГ 52.5 ММ)
module module_bridge() {
    translate([bridge_x - 10, -38, body_thickness]) {
        cube([40, 76, 3]); // Базовая пластина
        for (i = [0:5]) {
            translate([5, 11.75 + i * 10.5 - 4.5, 3])
            cube([18, 9, 8]); // 6 седел
        }
    }
}

// 4. ДВА ХАМБАКЕРА В РАМКАХ (ШАГ 52 ММ)
module module_pickups() {
    for (px = [bridge_pu_x, neck_pu_x]) {
        translate([px, 0, body_thickness]) {
            // Пластиковая рамка (89 x 45 x 4 мм)
            color("Black")
            translate([-22.5, -44.5, 0]) cube([45, 89, 4]);
            // Две катушки датчика
            color("White") {
                translate([-17, -34, 2]) cube([16, 68, 12]);
                translate([1,   -34, 2]) cube([16, 68, 12]);
            }
        }
    }
}

// 5. ЕМКОСТНОЙ СЕНСОРНЫЙ ЭКРАН 2.8" IPS (240x320)
module module_screen() {
    translate([screen_x - 25, screen_y - 43, body_thickness - 3]) {
        cube([50, 86, 4]); // Стекло тачскрина
        color("DeepPink")
        translate([4, 10, 4.1]) cube([42, 60, 0.5]); // Активная зона дисплея
    }
}

// 6. ВНУТРЕННЯЯ ЭЛЕКТРОНИКА (ESP32-S3, PCM5102A, АКБ 18650)
module module_electronics() {
    // Плата ESP32-S3 DevKitC-1 (55 x 28 мм)
    translate([bridge_x - 20, -40, 5])
    cube([55, 28, 10]);
    
    // ЦАП PCM5102A (30 x 20 мм)
    translate([bridge_x + 45, -35, 5])
    cube([30, 20, 8]);
    
    // Аккумулятор 18650 (65 x 18 мм)
    color("Orange")
    translate([bridge_x - 15, -90, 12])
    rotate([0, 90, 0]) cylinder(h = 65, d = 18.5);
}

// 7. КРУТИЛКИ, КИЛЛСВИТЧ И 3-ПОЗИЦИОННЫЙ ТУМБЛЕР
module module_controls() {
    // Громкость и Тон (потенциометры)
    translate([bridge_x + 15, -110, body_thickness]) cylinder(h = 16, d = 18);
    translate([bridge_x + 55, -115, body_thickness]) cylinder(h = 16, d = 18);
    
    // Аркадная кнопка пулеметного киллсвитча
    color("Red")
    translate([killswitch_x, killswitch_y, body_thickness]) cylinder(h = 10, d = 24);
}

// 8. ШЕСТЬ СТРУН (ПРОВЕРКА ЦЕНТРОВКИ НАД МАГНИТАМИ И ГРИФОМ)
module module_strings() {
    z_str = body_thickness + 10.5;
    for (i = [0:5]) {
        y_nut    = -17.5 + i * 7.0;  // 35 мм между 1 и 6 на порожке
        y_bridge = -26.25 + i * 10.5; // 52.5 мм на бридже Wilkinson
        hull() {
            translate([0, y_nut, z_str]) sphere(d = 1.2);
            translate([bridge_x, y_bridge, z_str]) sphere(d = 1.2);
        }
    }
}
