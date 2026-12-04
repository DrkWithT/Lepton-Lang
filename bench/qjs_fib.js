var fib = (n) => {
    if (n < 2) {
        return n;
    } else {
        return fib(n - 1) + fib(n - 2);
    }
};

var ans = fib(30);

if (ans != 832040) {
    console.error("Expected 832040");
    std.exit(1);
}
