// Implementação do minimp3 (domínio público, CC0), compilada só neste arquivo.
// Só MP3 (camada 3): MP1 e MP2 ficam de fora para economizar memória de código.

#define MINIMP3_IMPLEMENTATION
#define MINIMP3_ONLY_MP3
#define MINIMP3_NO_SIMD
#include "minimp3.h"
