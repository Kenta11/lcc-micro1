int __div(int a, int b)
{
    unsigned x = a < 0 ? 0u - a : a;
    unsigned y = b < 0 ? 0u - b : b;
    unsigned q = x / y;
    return (a < 0) != (b < 0) ? 0u - q : q;
}
