#include "seguranca.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>

/* ---------- SHA-256 (implementação própria, sem bibliotecas externas) ---------- */

static const uint32_t K[64] = {
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
    0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
    0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
    0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
    0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
    0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
    0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
};

#define ROTD(x, n) (((x) >> (n)) | ((x) << (32 - (n))))

static void processar_bloco(uint32_t h[8], const unsigned char *p) {
    uint32_t w[64];
    for (int i = 0; i < 16; i++)
        w[i] = ((uint32_t)p[4*i] << 24) | ((uint32_t)p[4*i+1] << 16) | ((uint32_t)p[4*i+2] << 8) | p[4*i+3];
    for (int i = 16; i < 64; i++) {
        uint32_t s0 = ROTD(w[i-15], 7) ^ ROTD(w[i-15], 18) ^ (w[i-15] >> 3);
        uint32_t s1 = ROTD(w[i-2], 17) ^ ROTD(w[i-2], 19) ^ (w[i-2] >> 10);
        w[i] = w[i-16] + s0 + w[i-7] + s1;
    }
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
    for (int i = 0; i < 64; i++) {
        uint32_t S1 = ROTD(e, 6) ^ ROTD(e, 11) ^ ROTD(e, 25);
        uint32_t ch = (e & f) ^ (~e & g);
        uint32_t t1 = hh + S1 + ch + K[i] + w[i];
        uint32_t S0 = ROTD(a, 2) ^ ROTD(a, 13) ^ ROTD(a, 22);
        uint32_t mj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t t2 = S0 + mj;
        hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
}

static void sha256(const unsigned char *dados, size_t n, unsigned char saida[32]) {
    uint32_t h[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    size_t i = 0;
    for (; i + 64 <= n; i += 64) processar_bloco(h, dados + i);

    unsigned char fim[128];
    size_t resto = n - i;
    memcpy(fim, dados + i, resto);
    fim[resto++] = 0x80;
    size_t total = (resto <= 56) ? 64 : 128;
    memset(fim + resto, 0, total - resto);
    uint64_t bits = (uint64_t)n * 8;
    for (int k = 0; k < 8; k++) fim[total - 1 - k] = (unsigned char)(bits >> (8 * k));
    processar_bloco(h, fim);
    if (total == 128) processar_bloco(h, fim + 64);

    for (int k = 0; k < 8; k++) {
        saida[4*k]   = (unsigned char)(h[k] >> 24);
        saida[4*k+1] = (unsigned char)(h[k] >> 16);
        saida[4*k+2] = (unsigned char)(h[k] >> 8);
        saida[4*k+3] = (unsigned char)(h[k]);
    }
}

/* ---------- Armazenamento de senhas ---------- */

#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#else
#include <errno.h>
#endif

#define TAM_SAL_BYTES 16
#define TAM_HASH_BYTES 32
#define ITERACOES_PBKDF2 600000U
#define MAX_ITERACOES_PBKDF2 2000000U
#define TAM_SAL_HEX (TAM_SAL_BYTES * 2)
#define TAM_HASH_HEX (TAM_HASH_BYTES * 2)
#define TAM_HASH_NOVO 128

static void para_hex(const unsigned char *b, size_t n, char *saida) {
    static const char *H = "0123456789abcdef";
    for (size_t i = 0; i < n; i++) {
        saida[2*i] = H[b[i] >> 4];
        saida[2*i+1] = H[b[i] & 15];
    }
    saida[2*n] = '\0';
}

static int de_hex(const char *hex, unsigned char *saida, size_t n) {
    if (!hex || strlen(hex) != n * 2) return 0;
    for (size_t i = 0; i < n; ++i) {
        unsigned char a = (unsigned char)hex[2*i];
        unsigned char b = (unsigned char)hex[2*i+1];
        int hi = (a >= '0' && a <= '9') ? a - '0' :
                 (a >= 'a' && a <= 'f') ? a - 'a' + 10 :
                 (a >= 'A' && a <= 'F') ? a - 'A' + 10 : -1;
        int lo = (b >= '0' && b <= '9') ? b - '0' :
                 (b >= 'a' && b <= 'f') ? b - 'a' + 10 :
                 (b >= 'A' && b <= 'F') ? b - 'A' + 10 : -1;
        if (hi < 0 || lo < 0) return 0;
        saida[i] = (unsigned char)((hi << 4) | lo);
    }
    return 1;
}

/* Usa a fonte aleatória criptograficamente segura do sistema operacional.
 * Em caso de falha, não existe fallback para rand() ou relógio do sistema. */
static int aleatorios_seguros(unsigned char *saida, size_t n) {
    if (!saida || n == 0) return 0;
#ifdef _WIN32
    while (n > 0) {
        ULONG bloco = n > 0xFFFFFFFFU ? 0xFFFFFFFFU : (ULONG)n;
        if (BCryptGenRandom(NULL, saida, bloco,
                            BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0) return 0;
        saida += bloco;
        n -= bloco;
    }
    return 1;
#else
    FILE *f = fopen("/dev/urandom", "rb");
    if (!f) return 0;
    size_t lidos = 0;
    while (lidos < n) {
        size_t r = fread(saida + lidos, 1, n - lidos, f);
        if (r == 0) {
            if (ferror(f) && errno == EINTR) { clearerr(f); continue; }
            fclose(f);
            return 0;
        }
        lidos += r;
    }
    if (fclose(f) != 0) return 0;
    return 1;
#endif
}

#ifndef _WIN32
/* HMAC-SHA-256 usado apenas como fallback portátil fora do Windows.
 * O bloco da mensagem é limitado porque PBKDF2 só passa mensagens de até
 * 32 bytes; a chave é normalizada uma única vez antes das iterações. */
static void preparar_hmac(const unsigned char *chave, size_t tam_chave,
                          unsigned char ipad[64], unsigned char opad[64]) {
    unsigned char k[64] = {0};
    if (tam_chave > sizeof(k)) {
        sha256(chave, tam_chave, k);
    } else if (tam_chave > 0) {
        memcpy(k, chave, tam_chave);
    }
    for (size_t i = 0; i < 64; ++i) {
        ipad[i] = (unsigned char)(k[i] ^ 0x36);
        opad[i] = (unsigned char)(k[i] ^ 0x5c);
    }
    memset(k, 0, sizeof(k));
}

static void hmac_preparado(const unsigned char ipad[64],
                           const unsigned char opad[64],
                           const unsigned char *dados, size_t tam_dados,
                           unsigned char saida[32]) {
    unsigned char interno[96], externo[96], dig[32];
    if (tam_dados > 32) { memset(saida, 0, 32); return; }
    memcpy(interno, ipad, 64);
    if (tam_dados) memcpy(interno + 64, dados, tam_dados);
    sha256(interno, 64 + tam_dados, dig);
    memcpy(externo, opad, 64);
    memcpy(externo + 64, dig, sizeof(dig));
    sha256(externo, sizeof(externo), saida);
    memset(dig, 0, sizeof(dig));
    memset(interno, 0, sizeof(interno));
    memset(externo, 0, sizeof(externo));
}

static int pbkdf2_sha256(const unsigned char *senha, size_t tam_senha,
                         const unsigned char *sal, size_t tam_sal,
                         uint32_t iteracoes, unsigned char saida[32]) {
    if (!senha || !sal || !saida || tam_sal > 28 || iteracoes == 0) return 0;
    unsigned char ipad[64], opad[64], msg[32], u[32], t[32];
    preparar_hmac(senha, tam_senha, ipad, opad);
    memcpy(msg, sal, tam_sal);
    /* Primeiro bloco de saída: INT_32_BE(1). */
    msg[tam_sal] = 0; msg[tam_sal + 1] = 0;
    msg[tam_sal + 2] = 0; msg[tam_sal + 3] = 1;
    hmac_preparado(ipad, opad, msg, tam_sal + 4, u);
    memcpy(t, u, sizeof(t));
    for (uint32_t i = 1; i < iteracoes; ++i) {
        hmac_preparado(ipad, opad, u, sizeof(u), u);
        for (size_t j = 0; j < sizeof(t); ++j) t[j] ^= u[j];
    }
    memcpy(saida, t, sizeof(t));
    memset(ipad, 0, sizeof(ipad)); memset(opad, 0, sizeof(opad));
    memset(msg, 0, sizeof(msg)); memset(u, 0, sizeof(u)); memset(t, 0, sizeof(t));
    return 1;
}
#endif

static int derivar_senha(const char *senha, const unsigned char *sal,
                         size_t tam_sal, uint32_t iteracoes,
                         unsigned char saida[32]) {
    if (!senha || !sal || !saida || iteracoes == 0 ||
        iteracoes > MAX_ITERACOES_PBKDF2) return 0;
#ifdef _WIN32
    BCRYPT_ALG_HANDLE algoritmo = NULL;
    NTSTATUS st = BCryptOpenAlgorithmProvider(&algoritmo, BCRYPT_SHA256_ALGORITHM,
                                               NULL, BCRYPT_ALG_HANDLE_HMAC_FLAG);
    if (st < 0) return 0;
    size_t nsenha = strlen(senha);
    if (nsenha > 0xFFFFFFFFU || tam_sal > 0xFFFFFFFFU) {
        BCryptCloseAlgorithmProvider(algoritmo, 0);
        return 0;
    }
    st = BCryptDeriveKeyPBKDF2(algoritmo, (PUCHAR)senha, (ULONG)nsenha,
                               (PUCHAR)sal, (ULONG)tam_sal, (ULONGLONG)iteracoes,
                               saida, 32, 0);
    BCryptCloseAlgorithmProvider(algoritmo, 0);
    return st >= 0;
#else
    return pbkdf2_sha256((const unsigned char *)senha, strlen(senha), sal,
                         tam_sal, iteracoes, saida);
#endif
}

/* Compatibilidade com os hashes antigos: SHA256(sal_hex + senha). */
static void calcular_hash_legado(const char *sal, const char *senha, char hex64[65]) {
    unsigned char junto[512];
    size_t ns = strlen(sal), np = strlen(senha);
    if (ns + np >= sizeof(junto)) { hex64[0] = '\0'; return; }
    memcpy(junto, sal, ns);
    memcpy(junto + ns, senha, np);
    unsigned char dig[32];
    sha256(junto, ns + np, dig);
    para_hex(dig, sizeof(dig), hex64);
    memset(junto, 0, sizeof(junto));
    memset(dig, 0, sizeof(dig));
}

/* Mantido para compatibilidade com main.c antigo; não semeia PRNG. */
void seguranca_iniciar(void) { }

int hash_senha(const char *senha, char *saida, size_t tam) {
    if (!senha || !saida || tam < TAM_HASH_NOVO) return 0;
    saida[0] = '\0';
    unsigned char sal[TAM_SAL_BYTES], dig[TAM_HASH_BYTES];
    char sal_hex[TAM_SAL_HEX + 1], dig_hex[TAM_HASH_HEX + 1];
    if (!aleatorios_seguros(sal, sizeof(sal))) return 0;
    if (!derivar_senha(senha, sal, sizeof(sal), ITERACOES_PBKDF2, dig)) {
        memset(sal, 0, sizeof(sal));
        return 0;
    }
    para_hex(sal, sizeof(sal), sal_hex);
    para_hex(dig, sizeof(dig), dig_hex);
    int n = snprintf(saida, tam, "pbkdf2-sha256$%u$%s$%s",
                     ITERACOES_PBKDF2, sal_hex, dig_hex);
    memset(sal, 0, sizeof(sal)); memset(dig, 0, sizeof(dig));
    return n > 0 && (size_t)n < tam;
}

int verificar_senha(const char *senha, const char *armazenado) {
    if (!senha || !armazenado) return 0;

    /* Formato atual versionado: algoritmo$iterações$sal_hex$hash_hex. */
    const char *prefixo = "pbkdf2-sha256$";
    if (strncmp(armazenado, prefixo, strlen(prefixo)) == 0) {
        const char *p = armazenado + strlen(prefixo);
        char *fim = NULL;
        unsigned long it = strtoul(p, &fim, 10);
        if (fim == p || *fim != '$' || it == 0 || it > MAX_ITERACOES_PBKDF2) return 0;
        const char *sal_hex = fim + 1;
        const char *sep = strchr(sal_hex, '$');
        if (!sep || (size_t)(sep - sal_hex) != TAM_SAL_HEX ||
            strlen(sep + 1) != TAM_HASH_HEX) return 0;
        char sal_tmp[TAM_SAL_HEX + 1];
        memcpy(sal_tmp, sal_hex, TAM_SAL_HEX); sal_tmp[TAM_SAL_HEX] = '\0';
        unsigned char sal[TAM_SAL_BYTES], esperado[TAM_HASH_BYTES], calculado[TAM_HASH_BYTES];
        if (!de_hex(sal_tmp, sal, sizeof(sal)) ||
            !de_hex(sep + 1, esperado, sizeof(esperado))) return 0;
        if (!derivar_senha(senha, sal, sizeof(sal), (uint32_t)it, calculado)) return 0;
        unsigned char dif = 0;
        for (size_t i = 0; i < sizeof(calculado); ++i) dif |= (unsigned char)(calculado[i] ^ esperado[i]);
        memset(sal, 0, sizeof(sal)); memset(esperado, 0, sizeof(esperado));
        memset(calculado, 0, sizeof(calculado));
        return dif == 0;
    }

    /* Formato anterior de 16 caracteres hexadecimais + '$' + SHA-256 hex.
     * Só é aceito para contas existentes; o próximo login faz upgrade. */
    const char *cifrao = strchr(armazenado, '$');
    if (!cifrao || (size_t)(cifrao - armazenado) != 16 ||
        strlen(cifrao + 1) != 64) return 0;
    /* O formato antigo usava 8 bytes de sal representados por 16 hex chars. */
    char sal[17], hex[65];
    memcpy(sal, armazenado, 16); sal[16] = '\0';
    unsigned char valida_sal[8], esperado[TAM_HASH_BYTES];
    if (!de_hex(sal, valida_sal, sizeof(valida_sal)) ||
        !de_hex(cifrao + 1, esperado, sizeof(esperado))) return 0;
    calcular_hash_legado(sal, senha, hex);
    if (hex[0] == '\0') return 0;
    unsigned char dif = 0;
    for (size_t i = 0; i < 64; ++i) dif |= (unsigned char)(hex[i] ^ cifrao[1 + i]);
    memset(valida_sal, 0, sizeof(valida_sal)); memset(esperado, 0, sizeof(esperado));
    memset(hex, 0, sizeof(hex));
    return dif == 0;
}

int hash_senha_precisa_atualizacao(const char *armazenado) {
    if (!armazenado) return 1;
    const char *prefixo = "pbkdf2-sha256$";
    if (strncmp(armazenado, prefixo, strlen(prefixo)) != 0) return 1;
    const char *p = armazenado + strlen(prefixo);
    char *fim = NULL;
    unsigned long it = strtoul(p, &fim, 10);
    return fim == p || *fim != '$' || it < ITERACOES_PBKDF2 || it > MAX_ITERACOES_PBKDF2;
}
