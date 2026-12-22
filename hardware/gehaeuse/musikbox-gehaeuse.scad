// Musikbox-Holzgehaeuse, erzeugt von gen_gehaeuse.py - nicht von Hand aendern.
// explode: Platten auseinanderziehen (0 = zusammengebaut). innenleben: Bauteile zeigen.
explode = 0;      // [0:5:80]
innenleben = true;
figur = true;
$fn = 48;

// Deckel 170 x 170 x 9
translate(explode*[0,0,1]) color("BurlyWood") multmatrix([[1,0,0,-85],[0,1,0,-85],[0,0,1,140],[0,0,0,1]]) difference() {
  translate([0,0,-9]) linear_extrude(9) difference() {
    square([170,170]);
    translate([40,33]) circle(d=24);
    translate([85,33]) circle(d=24);
    translate([130,33]) circle(d=24);
    translate([140,140]) circle(d=7);
  }
  translate([0,0,-2]) linear_extrude(2.01) translate([85,103]) circle(d=70);
  translate([0,0,-9.01]) linear_extrude(3.01) translate([40,33]) circle(d=34);
  translate([0,0,-9.01]) linear_extrude(3.01) translate([85,33]) circle(d=34);
  translate([0,0,-9.01]) linear_extrude(3.01) translate([130,33]) circle(d=34);
  translate([0,0,-9.01]) linear_extrude(6.01) translate([140,140]) circle(d=20);
  translate([0,0,-9.01]) linear_extrude(7.01) translate([46.5,77]) circle(d=1.8);
  translate([0,0,-9.01]) linear_extrude(7.01) translate([46.5,129]) circle(d=1.8);
  translate([0,0,-9.01]) linear_extrude(7.01) translate([123.5,77]) circle(d=1.8);
  translate([0,0,-9.01]) linear_extrude(7.01) translate([123.5,129]) circle(d=1.8);
}
// Front 170 x 131 x 9
translate(explode*[0,-1,0]) color("BurlyWood") multmatrix([[1,0,0,-85],[0,0,-1,-85],[0,1,0,0],[0,0,0,1]]) difference() {
  translate([0,0,-9]) linear_extrude(9) difference() {
    square([170,131]);
    translate([75.25,51.113]) circle(d=4);
    translate([81.75,51.113]) circle(d=4);
    translate([88.25,51.113]) circle(d=4);
    translate([94.75,51.113]) circle(d=4);
    translate([72,56.742]) circle(d=4);
    translate([78.5,56.742]) circle(d=4);
    translate([85,56.742]) circle(d=4);
    translate([91.5,56.742]) circle(d=4);
    translate([98,56.742]) circle(d=4);
    translate([68.75,62.371]) circle(d=4);
    translate([75.25,62.371]) circle(d=4);
    translate([81.75,62.371]) circle(d=4);
    translate([88.25,62.371]) circle(d=4);
    translate([94.75,62.371]) circle(d=4);
    translate([101.25,62.371]) circle(d=4);
    translate([65.5,68]) circle(d=4);
    translate([72,68]) circle(d=4);
    translate([78.5,68]) circle(d=4);
    translate([85,68]) circle(d=4);
    translate([91.5,68]) circle(d=4);
    translate([98,68]) circle(d=4);
    translate([104.5,68]) circle(d=4);
    translate([68.75,73.629]) circle(d=4);
    translate([75.25,73.629]) circle(d=4);
    translate([81.75,73.629]) circle(d=4);
    translate([88.25,73.629]) circle(d=4);
    translate([94.75,73.629]) circle(d=4);
    translate([101.25,73.629]) circle(d=4);
    translate([72,79.258]) circle(d=4);
    translate([78.5,79.258]) circle(d=4);
    translate([85,79.258]) circle(d=4);
    translate([91.5,79.258]) circle(d=4);
    translate([98,79.258]) circle(d=4);
    translate([75.25,84.887]) circle(d=4);
    translate([81.75,84.887]) circle(d=4);
    translate([88.25,84.887]) circle(d=4);
    translate([94.75,84.887]) circle(d=4);
    translate([114.248,71.851]) circle(d=5);
    translate([112.254,79.289]) circle(d=5);
    translate([108.404,85.958]) circle(d=5);
    translate([102.958,91.404]) circle(d=5);
    translate([96.289,95.254]) circle(d=5);
    translate([88.851,97.248]) circle(d=5);
    translate([81.149,97.248]) circle(d=5);
    translate([73.711,95.254]) circle(d=5);
    translate([67.042,91.404]) circle(d=5);
    translate([61.596,85.958]) circle(d=5);
    translate([57.746,79.289]) circle(d=5);
    translate([55.752,71.851]) circle(d=5);
    translate([55.752,64.149]) circle(d=5);
    translate([57.746,56.711]) circle(d=5);
    translate([61.596,50.042]) circle(d=5);
    translate([67.042,44.596]) circle(d=5);
    translate([73.711,40.746]) circle(d=5);
    translate([81.149,38.752]) circle(d=5);
    translate([88.851,38.752]) circle(d=5);
    translate([96.289,40.746]) circle(d=5);
    translate([102.958,44.596]) circle(d=5);
    translate([108.404,50.042]) circle(d=5);
    translate([112.254,56.711]) circle(d=5);
    translate([114.248,64.149]) circle(d=5);
    translate([30,45]) circle(d=6.2);
  }
  translate([-0.01,-0.01,-9.01]) cube([9.01,131.02,4.51]);
  translate([161,-0.01,-9.01]) cube([9.01,131.02,4.51]);
  translate([0,0,-9.01]) linear_extrude(4.51) translate([85,68]) circle(d=67);
  translate([0,0,-9.01]) linear_extrude(6.01) translate([56,39]) circle(d=2);
  translate([0,0,-9.01]) linear_extrude(6.01) translate([56,97]) circle(d=2);
  translate([0,0,-9.01]) linear_extrude(6.01) translate([114,39]) circle(d=2);
  translate([0,0,-9.01]) linear_extrude(6.01) translate([114,97]) circle(d=2);
  translate([0,0,-9.01]) linear_extrude(5.01) translate([30,45]) circle(d=14);
}
// Rückwand 170 x 131 x 9
translate(explode*[0,1,0]) color("BurlyWood") multmatrix([[-1,0,0,85],[0,0,1,85],[0,1,0,0],[0,0,0,1]]) difference() {
  translate([0,0,-9]) linear_extrude(9) difference() {
    square([170,131]);
    translate([31.5,24.25]) offset(r=3) square([7,1.5]);
    translate([29.5,54.75]) offset(r=1) square([11,0.5]);
    translate([125,100]) circle(d=6.5);
  }
  translate([-0.01,-0.01,-9.01]) cube([9.01,131.02,4.51]);
  translate([161,-0.01,-9.01]) cube([9.01,131.02,4.51]);
  translate([0,0,-9.01]) linear_extrude(6.01) translate([25,19]) offset(r=2) square([20,12]);
  translate([0,0,-9.01]) linear_extrude(6.01) translate([23.75,50]) offset(r=2) square([22.5,10]);
  translate([0,0,-9.01]) linear_extrude(6.01) translate([125,100]) circle(d=16);
}
// Seite links 161 x 131 x 9
translate(explode*[-1,0,0]) color("BurlyWood") multmatrix([[0,0,-1,-85],[-1,0,0,80.5],[0,1,0,0],[0,0,0,1]]) difference() {
  translate([0,0,-9]) linear_extrude(9) difference() {
    square([161,131]);
  }
}
// Seite rechts 161 x 131 x 9
translate(explode*[1,0,0]) color("BurlyWood") multmatrix([[0,0,1,85],[1,0,0,-80.5],[0,1,0,0],[0,0,0,1]]) difference() {
  translate([0,0,-9]) linear_extrude(9) difference() {
    square([161,131]);
  }
}
// Boden 151 x 151 x 9
translate(explode*[0,0,-1]) color("BurlyWood") multmatrix([[1,0,0,-75.5],[0,-1,0,75.5],[0,0,-1,0],[0,0,0,1]]) difference() {
  translate([0,0,-9]) linear_extrude(9) difference() {
    square([151,151]);
    translate([5.5,145.5]) circle(d=4);
    translate([5.5,5.5]) circle(d=4);
    translate([145.5,145.5]) circle(d=4);
    translate([145.5,5.5]) circle(d=4);
    translate([7.5,19.5]) circle(d=3.4);
    translate([139.5,19.5]) circle(d=3.4);
    translate([7.5,111]) circle(d=3.4);
    translate([139.5,111]) circle(d=3.4);
  }
}

if (innenleben) {
  translate(explode*[0,0,0]) color("#c99a5b") translate([-76,-76,9]) cube([12,12,122]);  // Eckleiste 12x12
  translate(explode*[0,0,0]) color("#c99a5b") translate([-76,64,9]) cube([12,12,122]);  // Eckleiste 12x12
  translate(explode*[0,0,0]) color("#c99a5b") translate([64,-76,9]) cube([12,12,122]);  // Eckleiste 12x12
  translate(explode*[0,0,0]) color("#c99a5b") translate([64,64,9]) cube([12,12,122]);  // Eckleiste 12x12
  translate(explode*[0,0,-1]) color("#1f6f4a") translate([-72,-39.5,19]) cube([139.5,99.5,1.6]);  // Trägerplatine 139,5 x 99,5
  translate(explode*[0,0,-1]) color("#c8a24a") translate([-68,56,9]) cylinder(d=5.5,h=10);  // Abstandsbolzen M3 x 10
  translate(explode*[0,0,-1]) color("#c8a24a") translate([64,56,9]) cylinder(d=5.5,h=10);  // Abstandsbolzen M3 x 10
  translate(explode*[0,0,-1]) color("#c8a24a") translate([-68,-35.5,9]) cylinder(d=5.5,h=10);  // Abstandsbolzen M3 x 10
  translate(explode*[0,0,-1]) color("#c8a24a") translate([64,-35.5,9]) cylinder(d=5.5,h=10);  // Abstandsbolzen M3 x 10
  translate(explode*[0,0,-1]) color("#202020") translate([-23.25,-2,20.6]) cube([2.5,56,8.5]);  // Buchsenleiste 1x22
  translate(explode*[0,0,-1]) color("#202020") translate([-0.39,-2,20.6]) cube([2.5,56,8.5]);  // Buchsenleiste 1x22
  translate(explode*[0,0,-1]) color("#2a2a2e") translate([-23.27,-2.5,31.6]) cube([25.4,63.5,1.6]);  // ESP32-S3-DevKitC-1 (U1)
  translate(explode*[0,0,-1]) color("#b8bcc2") translate([-19.57,42,33.2]) cube([18,18,3.1]);  // ESP32-S3-DevKitC-1 (U1)
  translate(explode*[0,0,-1]) color("#202020") translate([18,-1.25,20.6]) cube([48,2.5,8.5]);  // Buchsenleiste 1x19
  translate(explode*[0,0,-1]) color("#202020") translate([18,-26.65,20.6]) cube([48,2.5,8.5]);  // Buchsenleiste 1x19
  translate(explode*[0,0,-1]) color("#2a2a2e") translate([15,-26.65,31.6]) cube([57.8,27.9,1.6]);  // ESP32-DevKitC V4 (U6, Bluetooth)
  translate(explode*[0,0,-1]) color("#b8bcc2") translate([52.8,-21.7,33.2]) cube([20,18,3.1]);  // ESP32-DevKitC V4 (U6, Bluetooth)
  translate(explode*[0,0,-1]) color("#3a6fb5") translate([11,40.4,29.1]) cube([13.6,15.1,1.6]);  // Pololu S7V8F3 3,3 V (U2)
  translate(explode*[0,0,-1]) color("#3a6fb5") translate([26,40.4,29.1]) cube([13.6,15.1,1.6]);  // Pololu U1V11F5 5 V (U3)
  translate(explode*[0,0,-1]) color("#1d3c8f") translate([10,8.4,29.1]) cube([19.2,21.1,1.6]);  // MAX98357A Verstaerker (U4)
  translate(explode*[0,0,-1]) color("#151515") translate([38.5,28,20.6]) cube([19,7,4.5]);  // 74AHCT125 (U5)
  translate(explode*[0,0,-1]) color("#151515") translate([2.5,-43,20.6]) cube([9,19,9]);  // Wannenstecker RFID (J3)
  translate(explode*[0,0,-1]) color("#f2efe6") translate([-27,-36.5,20.6]) cube([12,6,7]);  // JST-XH Tasten (J6)
  translate(explode*[0,0,-1]) color("#f2efe6") translate([-13,-36.5,20.6]) cube([12,6,7]);  // JST-XH Drehgeber (J7)
  translate(explode*[0,0,-1]) color("#f2efe6") translate([24,-36.5,20.6]) cube([12,6,7]);  // JST-XH SD (J4)
  translate(explode*[0,0,-1]) color("#2453a6") translate([-66.7,38.73,21.6]) cube([30,10,1.6]);  // Schutzplatine 1S LiFePO4 (U8)
  translate(explode*[0,0,-1]) color("#2453a6") translate([-66.7,16.23,21.6]) cube([26,18,1.6]);  // TP5000 Lademodul 3,6 V (U7)
  translate(explode*[0,0,-1]) color("#151515") translate([-56.7,22.2,23.2]) cube([6,6,1]);  // TP5000 Lademodul 3,6 V (U7)
  translate(explode*[0,0,-1]) color("#5b2a86") translate([-66.7,-14.35,21.6]) cube([33,24,1.6]);  // DAC PCM5102A (U9)
  translate(explode*[0,0,-1]) color("#f2efe6") translate([-69.5,-31,20.6]) cube([12.5,6,7]);  // JST-XH Klinke (J8)
  translate(explode*[0,0,-1]) color("#f2efe6") translate([-62.5,53,20.6]) cube([7.5,6,7]);  // JST-XH Akku (J1)
  translate(explode*[0,0,-1]) color("#f2efe6") translate([-51.5,53,20.6]) cube([7.5,6,7]);  // JST-XH USB 5 V (J9)
  translate(explode*[0,0,-1]) color("#1c3f7a") translate([33,12,20.6]) cylinder(d=8,h=12);  // Elko 470 µF (C1)
  translate(explode*[0,0,-1]) color("#1a1a1a") translate([-50,-74,9]) cube([80,30,22]);  // Akkuhalter 26650
  translate(explode*[0,0,-1]) color("#2f8f9d") translate([-42.5,-59,24]) rotate([0,90,0]) cylinder(d=26,h=65);  // LiFePO4-Zelle 26650
  translate(explode*[0,1,0]) color("#d8b07a") translate([37,62,12.8]) cube([26,14,9]);  // Konsole (Breakout)
  translate(explode*[0,1,0]) color("#2453a6") translate([43,67,21.8]) cube([14,15,1.6]);  // USB-C-Buchse (Breakout)
  translate(explode*[0,1,0]) color("#c9ccd0") translate([45.5,74.6,23.4]) cube([9,7.4,3.2]);  // USB-C-Buchse (Breakout)
  translate(explode*[0,1,0]) color("#d8b07a") translate([37,62,43.5]) cube([26,14,9]);  // Konsole (Breakout)
  translate(explode*[0,1,0]) color("#1f3f7a") translate([37.3,59.1,52.5]) cube([25.4,22.9,1.6]);  // microSD-Breakout
  translate(explode*[0,1,0]) color("#c9ccd0") translate([43,68,54.1]) cube([14,14,1.8]);  // microSD-Breakout
  translate(explode*[0,1,0]) color("#9aa0a6") translate([-40,61,100]) rotate([-90,0,0]) cylinder(d=13,h=18);  // Kippschalter Ein/Aus
  translate(explode*[0,1,0]) color("#c9ccd0") translate([-40,85,100]) rotate([-90,0,0]) cylinder(d=3,h=12);  // Kippschalter Ein/Aus
  translate(explode*[0,0,-1]) color("#2b2b2b") translate([-66,45,-4]) cylinder(d=15,h=4);  // Gummifuss Ø15
  translate(explode*[0,0,-1]) color("#2b2b2b") translate([66,45,-4]) cylinder(d=15,h=4);  // Gummifuss Ø15
  translate(explode*[0,0,-1]) color("#2b2b2b") translate([-66,-50,-4]) cylinder(d=15,h=4);  // Gummifuss Ø15
  translate(explode*[0,0,-1]) color("#2b2b2b") translate([66,-50,-4]) cylinder(d=15,h=4);  // Gummifuss Ø15
  translate(explode*[0,-1,0]) color("#c9ccd0") translate([-55,-87.5,45]) rotate([-90,0,0]) cylinder(d=9,h=2.5);  // Klinkenbuchse 3,5 mm (J8)
  translate(explode*[0,-1,0]) color("#2b2b2b") translate([-55,-80,45]) rotate([-90,0,0]) cylinder(d=11,h=16);  // Klinkenbuchse 3,5 mm (J8)
  translate(explode*[0,-1,0]) color("#3b3b3b") translate([0,-80.5,68]) rotate([-90,0,0]) cylinder(d=50,h=3);  // Lautsprecher 50 mm
  translate(explode*[0,-1,0]) color("#555555") translate([0,-80.5,68]) rotate([-90,0,0]) cylinder(d=40,h=1.2);  // Lautsprecher 50 mm
  translate(explode*[0,-1,0]) color("#2a2a2a") translate([0,-77.5,68]) rotate([-90,0,0]) cylinder(d=32,h=25);  // Lautsprecher 50 mm
  translate(explode*[0,-1,0]) color("#1d1d1d") translate([0,-78.9,68]) rotate([-90,0,0]) difference() { cylinder(d=65.6,h=1.6); translate([0,0,-0.1]) cylinder(d=52.3,h=1.8); }  // LED-Ring 24 x WS2812
  translate(explode*[0,-1,0]) color("#ffd9a0") translate([26.748,-80.5,69.351]) cube([5,1.6,5]);  // LED-Ring 24 x WS2812
  translate(explode*[0,-1,0]) color("#ffd9a0") translate([24.754,-80.5,76.789]) cube([5,1.6,5]);  // LED-Ring 24 x WS2812
  translate(explode*[0,-1,0]) color("#ffd9a0") translate([20.904,-80.5,83.458]) cube([5,1.6,5]);  // LED-Ring 24 x WS2812
  translate(explode*[0,-1,0]) color("#ffd9a0") translate([15.458,-80.5,88.904]) cube([5,1.6,5]);  // LED-Ring 24 x WS2812
  translate(explode*[0,-1,0]) color("#ffd9a0") translate([8.789,-80.5,92.754]) cube([5,1.6,5]);  // LED-Ring 24 x WS2812
  translate(explode*[0,-1,0]) color("#ffd9a0") translate([1.351,-80.5,94.748]) cube([5,1.6,5]);  // LED-Ring 24 x WS2812
  translate(explode*[0,-1,0]) color("#ffd9a0") translate([-6.351,-80.5,94.748]) cube([5,1.6,5]);  // LED-Ring 24 x WS2812
  translate(explode*[0,-1,0]) color("#ffd9a0") translate([-13.789,-80.5,92.754]) cube([5,1.6,5]);  // LED-Ring 24 x WS2812
  translate(explode*[0,-1,0]) color("#ffd9a0") translate([-20.458,-80.5,88.904]) cube([5,1.6,5]);  // LED-Ring 24 x WS2812
  translate(explode*[0,-1,0]) color("#ffd9a0") translate([-25.904,-80.5,83.458]) cube([5,1.6,5]);  // LED-Ring 24 x WS2812
  translate(explode*[0,-1,0]) color("#ffd9a0") translate([-29.754,-80.5,76.789]) cube([5,1.6,5]);  // LED-Ring 24 x WS2812
  translate(explode*[0,-1,0]) color("#ffd9a0") translate([-31.748,-80.5,69.351]) cube([5,1.6,5]);  // LED-Ring 24 x WS2812
  translate(explode*[0,-1,0]) color("#ffd9a0") translate([-31.748,-80.5,61.649]) cube([5,1.6,5]);  // LED-Ring 24 x WS2812
  translate(explode*[0,-1,0]) color("#ffd9a0") translate([-29.754,-80.5,54.211]) cube([5,1.6,5]);  // LED-Ring 24 x WS2812
  translate(explode*[0,-1,0]) color("#ffd9a0") translate([-25.904,-80.5,47.542]) cube([5,1.6,5]);  // LED-Ring 24 x WS2812
  translate(explode*[0,-1,0]) color("#ffd9a0") translate([-20.458,-80.5,42.096]) cube([5,1.6,5]);  // LED-Ring 24 x WS2812
  translate(explode*[0,-1,0]) color("#ffd9a0") translate([-13.789,-80.5,38.246]) cube([5,1.6,5]);  // LED-Ring 24 x WS2812
  translate(explode*[0,-1,0]) color("#ffd9a0") translate([-6.351,-80.5,36.252]) cube([5,1.6,5]);  // LED-Ring 24 x WS2812
  translate(explode*[0,-1,0]) color("#ffd9a0") translate([1.351,-80.5,36.252]) cube([5,1.6,5]);  // LED-Ring 24 x WS2812
  translate(explode*[0,-1,0]) color("#ffd9a0") translate([8.789,-80.5,38.246]) cube([5,1.6,5]);  // LED-Ring 24 x WS2812
  translate(explode*[0,-1,0]) color("#ffd9a0") translate([15.458,-80.5,42.096]) cube([5,1.6,5]);  // LED-Ring 24 x WS2812
  translate(explode*[0,-1,0]) color("#ffd9a0") translate([20.904,-80.5,47.542]) cube([5,1.6,5]);  // LED-Ring 24 x WS2812
  translate(explode*[0,-1,0]) color("#ffd9a0") translate([24.754,-80.5,54.211]) cube([5,1.6,5]);  // LED-Ring 24 x WS2812
  translate(explode*[0,-1,0]) color("#ffd9a0") translate([26.748,-80.5,61.649]) cube([5,1.6,5]);  // LED-Ring 24 x WS2812
  translate(explode*[0,-1,0]) color("#333333") translate([0,-77.3,68]) rotate([-90,0,0]) difference() { cylinder(d=67,h=1.3); translate([0,0,-0.1]) cylinder(d=46,h=1.5); }  // Moosgummi-Ring
  translate(explode*[0,-1,0]) color("#d8b07a") translate([-36,-76,91]) cube([72,9,13]);  // Halteplatte Lautsprecher
  translate(explode*[0,-1,0]) color("#d8b07a") translate([-36,-76,36]) cube([72,9,9]);  // Halteplatte Lautsprecher
  translate(explode*[0,-1,0]) color("#d8b07a") translate([23,-76,45]) cube([13,9,46]);  // Halteplatte Lautsprecher
  translate(explode*[0,-1,0]) color("#d8b07a") translate([-36,-76,45]) cube([13,9,46]);  // Halteplatte Lautsprecher
  translate(explode*[0,-1,0]) color("#d8b07a") translate([-36,-76,32]) cube([72,5,4]);  // Halteplatte Lautsprecher
  translate(explode*[0,0,1]) color("#f2b705") translate([-45,-52,140]) cylinder(d=22,h=6);  // Arcade-Taster 24 mm (Zurück)
  translate(explode*[0,0,1]) color("#e9e9e9") translate([-45,-52,140]) cylinder(d=30,h=2.5);  // Arcade-Taster 24 mm (Zurück)
  translate(explode*[0,0,1]) color("#d9d9d9") translate([-45,-52,109]) cylinder(d=24,h=22);  // Arcade-Taster 24 mm (Zurück)
  translate(explode*[0,0,1]) color("#d9d9d9") translate([-45,-52,127]) cylinder(d=30,h=4);  // Arcade-Taster 24 mm (Zurück)
  translate(explode*[0,0,1]) color("#2e9e5b") translate([0,-52,140]) cylinder(d=22,h=6);  // Arcade-Taster 24 mm (Play)
  translate(explode*[0,0,1]) color("#e9e9e9") translate([0,-52,140]) cylinder(d=30,h=2.5);  // Arcade-Taster 24 mm (Play)
  translate(explode*[0,0,1]) color("#d9d9d9") translate([0,-52,109]) cylinder(d=24,h=22);  // Arcade-Taster 24 mm (Play)
  translate(explode*[0,0,1]) color("#d9d9d9") translate([0,-52,127]) cylinder(d=30,h=4);  // Arcade-Taster 24 mm (Play)
  translate(explode*[0,0,1]) color("#2f7fd6") translate([45,-52,140]) cylinder(d=22,h=6);  // Arcade-Taster 24 mm (Vor)
  translate(explode*[0,0,1]) color("#e9e9e9") translate([45,-52,140]) cylinder(d=30,h=2.5);  // Arcade-Taster 24 mm (Vor)
  translate(explode*[0,0,1]) color("#d9d9d9") translate([45,-52,109]) cylinder(d=24,h=22);  // Arcade-Taster 24 mm (Vor)
  translate(explode*[0,0,1]) color("#d9d9d9") translate([45,-52,127]) cylinder(d=30,h=4);  // Arcade-Taster 24 mm (Vor)
  translate(explode*[0,0,1]) color("#3d2b1f") translate([55,55,140]) cylinder(d=30,h=16);  // Drehknopf Ø30
  translate(explode*[0,0,1]) color("#9aa0a6") translate([49,48.5,124]) cube([12,13,7]);  // Drehgeber EC11
  translate(explode*[0,0,1]) color("#1f4fa3") translate([-42.5,-12,118.4]) cube([85,60,1.6]);  // RFID-Leser PN5180
  translate(explode*[0,0,1]) color("#c8a24a") translate([-38.5,-8,120]) cylinder(d=5,h=11);  // Abstandshalter PN5180
  translate(explode*[0,0,1]) color("#c8a24a") translate([-38.5,44,120]) cylinder(d=5,h=11);  // Abstandshalter PN5180
  translate(explode*[0,0,1]) color("#c8a24a") translate([38.5,-8,120]) cylinder(d=5,h=11);  // Abstandshalter PN5180
  translate(explode*[0,0,1]) color("#c8a24a") translate([38.5,44,120]) cylinder(d=5,h=11);  // Abstandshalter PN5180
  if (figur) translate(explode*[0,0,1]) color("#e26d5a") translate([0,18,138]) cylinder(d=45,h=6);  // Beispielfigur
  if (figur) translate(explode*[0,0,1]) color("#f0a04b") translate([0,18,144]) cylinder(d=30,h=34);  // Beispielfigur
  if (figur) translate(explode*[0,0,1]) color("#f5d0a9") translate([0,18,190]) sphere(d=32);  // Beispielfigur
}
