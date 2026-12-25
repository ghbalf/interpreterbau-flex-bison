// Blöcke: Was darin angemeldet wird, gilt nur bis zur }
int64 aussen = 1;
{
    int64 innen = 2;
    print(aussen + innen);   // 3: außen ist auch innen bekannt
}
{
    int64 innen = 20;        // derselbe Name geht wieder: das erste innen gibt es nicht mehr
    print(aussen + innen);   // 21
}
// print(innen);             // wäre ein Fehler: unbekannte Variable innen
