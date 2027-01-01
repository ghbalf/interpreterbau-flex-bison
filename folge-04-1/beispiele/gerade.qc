// Gerade oder ungerade? Für die Zahlen von 1 bis 6
int64 zahl = 1;
while (zahl <= 6) {
    if (zahl % 2 == 0) {
        print(0);       // gerade
    } else {
        print(1);       // ungerade
    }
    zahl = zahl + 1;
}
