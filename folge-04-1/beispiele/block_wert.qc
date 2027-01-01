// Ein Block als Wert: last liefert ihn
int64 a = 7, b = 12;
int64 groesser = {
    if (a > b) {
        last a;
    }
    last b;
};
print(groesser);           // 12
int64 vorzeichen = {
    int64 d = a - b;
    if (d < 0) { last -1; }
    if (d > 0) { last 1; }
    last 0;
};
print(vorzeichen);         // -1
