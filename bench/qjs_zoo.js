var Zoo = {
    a: 1,
    b: 1,
    c: 1,
    d: 1,
    getA: () => this.a,
    getB: () => this.b,
    getC: () => this.c,
    getD: () => this.d,
}

var ans = 0, n = 10000;

for (; n > 0; n -= 1) {
    ans = ans + Zoo.getA() + Zoo.getB() + Zoo.getC() + Zoo.getD();
}
