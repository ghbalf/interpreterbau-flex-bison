// So oft halbieren, bis die Zahl ungerade ist
int64 zahl = 48;
{
    if (zahl % 2 == 0) {
        zahl /= 2;
        redo;              // zurück an den Anfang des Blocks
    }
}
print(zahl);               // 3
