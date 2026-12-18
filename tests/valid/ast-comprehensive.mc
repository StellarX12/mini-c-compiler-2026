int n;
int sum = 0;
read(n);
while (n > 0) {
    if (n != 2) { sum = sum + n; } else { write(n); }
    n = n - 1;
}
write(sum);
