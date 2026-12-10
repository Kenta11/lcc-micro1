int __mod(int a, int b)
{
    unsigned x = a < 0 ? 0u - a : a;
    unsigned y = b < 0 ? 0u - b : b;
    unsigned r = x % y;
    return a < 0 ? 0u - r : r;
}
