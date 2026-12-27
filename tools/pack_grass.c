// Kleen | The field tiles and walking effects use palette slots 13 and 14
// for the ground between leaves. Key only those pixels to transparency
// when packing the ROM. Keep every other tile and the editable PNGs intact.
#include <stdio.h>
#include <string.h>

static int IsGrassTile(unsigned tile)
{
    return (tile >= 0x10 && tile <= 0x13) || (tile >= 0x20 && tile <= 0x23);
}

int main(int argc, char **argv)
{
    unsigned char data[512 * 32];
    int tileset;
    FILE *file;
    size_t size;
    if (argc != 3 || (strcmp(argv[1], "tileset") && strcmp(argv[1], "effect")))
        return 1;
    tileset = !strcmp(argv[1], "tileset");
    file = fopen(argv[2], "rb+");
    if (!file)
    {
        perror(argv[2]);
        return 1;
    }
    size = fread(data, 1, sizeof(data), file);
    if (fgetc(file) != EOF || ferror(file) || !size || size % 32 || (tileset && size != sizeof(data)))
    {
        fprintf(stderr, "Unexpected grass tile layout in %s\n", argv[2]);
        fclose(file);
        return 1;
    }
    for (size_t i = 0; i < size; ++i)
    {
        if (tileset && !IsGrassTile(i / 32))
            continue;
        for (unsigned shift = 0; shift <= 4; shift += 4)
        {
            unsigned pixel = (data[i] >> shift) & 15;
            if (pixel == 13 || pixel == 14)
                data[i] &= ~(15u << shift);
        }
    }
    if (fseek(file, 0, SEEK_SET) || fwrite(data, 1, size, file) != size || fclose(file))
    {
        perror(argv[2]);
        return 1;
    }
    return 0;
}
