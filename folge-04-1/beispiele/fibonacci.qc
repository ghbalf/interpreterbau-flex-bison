// Fibonacci-Zahlen bis 100
int64 a = 1;
int64 b = 1;
while (a < 100) {
    print(a);
    int64 summe = a + b;
    a = b;
    b = summe;
}
