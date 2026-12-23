#include <windows.h>
#include <compressapi.h>
#include <stdio.h>
#include <stdlib.h>

static int pack(const char *input, const char *output, const char *rawName, const char *packedName)
{
    FILE *source = NULL, *include = NULL;
    COMPRESSOR_HANDLE compressor = NULL;
    unsigned char *text = NULL, *packed = NULL;
    SIZE_T size, bytes, i;
    long length;
    int status = 1;
    if (fopen_s(&source, input, "rb")) goto done;
    if (fseek(source, 0, SEEK_END) || (length = ftell(source)) <= 0 ||
        fseek(source, 0, SEEK_SET)) goto done;
    size = (SIZE_T)length;
    text = malloc(size);
    if (!text || fread(text, 1, size, source) != size) goto done;
    if (!CreateCompressor(COMPRESS_ALGORITHM_MSZIP, NULL, &compressor)) goto done;
    if (Compress(compressor, text, size, NULL, 0, &bytes) ||
        GetLastError() != ERROR_INSUFFICIENT_BUFFER) goto done;
    packed = malloc(bytes);
    if (!packed || !Compress(compressor, text, size, packed, bytes, &bytes)) goto done;
    if (fopen_s(&include, output, "w")) goto done;
    fprintf(include, "static %s %s[%zu];\nstatic const unsigned char %s[] = {", rawName[0]=='g'?"unsigned char":"char", rawName, size, packedName);
    for (i = 0; i < bytes; ++i) {
        if (i % 16 == 0) fputs("\n    ", include);
        fprintf(include, "0x%02x,", (unsigned int)packed[i]);
    }
    fputs("\n};\n", include);
    status = fclose(include) == 0 ? 0 : 1;
done:
    if (status) fprintf(stderr,"Unable to pack %s.\n",input);
    if (source) fclose(source);
    if (compressor) CloseCompressor(compressor);
    free(packed);
    free(text);
    return status;
}

int main(void)
{
    if(pack("src/scene.hlsl",".build-cache/scene.inc","shaders","packedShaders")) return 1;
#ifdef SOURCE_BUILD
    return pack("src/production.hlsl",".build-cache/production.inc","gpuSource","packedGpu");
#else
    return 0;
#endif
}
