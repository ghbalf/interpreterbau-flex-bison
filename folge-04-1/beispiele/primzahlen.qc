// Primzahlen bis 50
for (int64 zahl = 2; zahl <= 50; zahl++) {
    if (zahl > 2 && zahl % 2 == 0) {
        continue;                  // gerade Zahlen: gleich zur nächsten
    }
    int64 prim = 1;
    for (int64 teiler = 3; teiler * teiler <= zahl; teiler += 2) {
        if (zahl % teiler == 0) {
            prim = 0;
            break;                 // ein Teiler reicht, nicht weitersuchen
        }
    }
    if (prim) {
        print(zahl);
    }
}
