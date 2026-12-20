#include "validacao.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <errno.h>
#include <math.h>

/* Conta pontos de código UTF-8, ignorando CR e LF para tratar quebras de linha
   como separadores entre palavras e não como caracteres do limite do campo. */
int contar_caracteres_sem_quebras(const char *texto) {
    if (!texto) return 0;
    int total = 0;
    const unsigned char *p = (const unsigned char *)texto;
    while (*p) {
        if (*p == '\n' || *p == '\r') {
            ++p;
            continue;
        }
        if ((*p & 0xC0) != 0x80) total++;
        ++p;
    }
    return total;
}

/* ---------- Texto numérico ---------- */

void remover_formatacao_numerica(const char *entrada, char *saida, size_t tam_max) {
    if (!saida || tam_max == 0) return;
    saida[0] = '\0';
    if (!entrada) return;
    size_t idx = 0;
    for (size_t i = 0; entrada[i] != '\0' && idx < tam_max - 1; i++) {
        if (entrada[i] >= '0' && entrada[i] <= '9') saida[idx++] = entrada[i];
    }
    saida[idx] = '\0';
}

static int so_digitos(const char *s, size_t tamanho) {
    if (!s || strlen(s) != tamanho) return 0;
    for (size_t i = 0; i < tamanho; i++)
        if (s[i] < '0' || s[i] > '9') return 0;
    return 1;
}

/* ---------- Documentos ---------- */

/* Regra do projeto: o CPF/CNPJ só precisa ter a quantidade certa de dígitos
 * (não conferimos os dígitos verificadores, para permitir dados fictícios). */
int validar_cpf(const char *d)  { return so_digitos(d, 11); }
int validar_cnpj(const char *d) { return so_digitos(d, 14); }

int validar_telefone(const char *d) {
    if (!d) return 0;
    size_t n = strlen(d);
    if (n != 10 && n != 11) return 0;
    if (!so_digitos(d, n)) return 0;
    int ddd = (d[0] - '0') * 10 + (d[1] - '0');
    if (ddd < 11) return 0;
    if (n == 11 && d[2] != '9') return 0;   /* celular começa com 9 */
    return 1;
}

int validar_cep(const char *d) { return so_digitos(d, 8); }

/* ---------- E-mail e senha ---------- */

int validar_email_estrito(const char *email) {
    if (!email) return 0;
    size_t len = strlen(email);
    if (len == 0 || len > 254) return 0;

    const char *proibidos = "!&=_'-+,[] ";
    for (size_t i = 0; i < len; i++) {
        if (strchr(proibidos, email[i])) return 0;
    }
    if (email[0] == '.' || email[len - 1] == '.') return 0;
    if (strstr(email, "..")) return 0;

    const char *at = strchr(email, '@');
    if (!at || at == email || strchr(at + 1, '@')) return 0;

    const char *dominio = at + 1;
    const char *ponto = strchr(dominio, '.');
    if (!ponto || ponto == dominio) return 0;      /* precisa de "algo.algo" depois do @ */
    return 1;
}

void validar_regras_senha(const char *senha, int *low, int *up, int *num, int *spec) {
    *low = *up = *num = *spec = 0;
    if (!senha) return;
    for (size_t i = 0; senha[i] != '\0'; i++) {
        unsigned char c = (unsigned char)senha[i];
        if (c >= 'a' && c <= 'z') *low = 1;
        else if (c >= 'A' && c <= 'Z') *up = 1;
        else if (c >= '0' && c <= '9') *num = 1;
        else if (c > 32 && c < 127) *spec = 1;   /* demais símbolos ASCII visíveis */
    }
}

/* ---------- Leitura de números ---------- */

static void aparar(const char *txt, char *saida, size_t tam) {
    while (*txt == ' ' || *txt == '\t' || *txt == '\n' || *txt == '\r') txt++;
    size_t n = strlen(txt);
    while (n > 0 && (txt[n-1] == ' ' || txt[n-1] == '\t' || txt[n-1] == '\n' || txt[n-1] == '\r')) n--;
    if (n >= tam) n = tam - 1;
    memcpy(saida, txt, n);
    saida[n] = '\0';
}

int ler_inteiro(const char *txt, long min, long max, long *saida) {
    if (!txt) return 0;
    char buf[64];
    aparar(txt, buf, sizeof(buf));
    if (buf[0] == '\0') return 0;
    size_t i = (buf[0] == '-' || buf[0] == '+') ? 1 : 0;
    if (buf[i] == '\0') return 0;
    for (size_t k = i; buf[k] != '\0'; k++)
        if (buf[k] < '0' || buf[k] > '9') return 0;

    errno = 0;
    char *fim = NULL;
    long v = strtol(buf, &fim, 10);
    if (errno != 0 || *fim != '\0') return 0;
    if (v < min || v > max) return 0;
    if (saida) *saida = v;
    return 1;
}

int ler_decimal(const char *txt, double min, double max, double *saida) {
    if (!txt) return 0;
    char buf[64], limpo[64];
    aparar(txt, buf, sizeof(buf));
    if (buf[0] == '\0') return 0;

    int tem_virgula = strchr(buf, ',') != NULL;
    size_t j = 0;
    for (size_t i = 0; buf[i] != '\0' && j < sizeof(limpo) - 1; i++) {
        char c = buf[i];
        if (c >= '0' && c <= '9') { limpo[j++] = c; }
        else if (c == ',') { limpo[j++] = '.'; }
        else if (c == '.') { if (!tem_virgula) limpo[j++] = '.'; }   /* com vírgula, o ponto é milhar */
        else if ((c == '-' || c == '+') && i == 0) { limpo[j++] = c; }
        else return 0;
    }
    limpo[j] = '\0';

    int pontos = 0, digitos = 0;
    for (size_t k = 0; limpo[k] != '\0'; k++) {
        if (limpo[k] == '.') pontos++;
        else if (limpo[k] >= '0' && limpo[k] <= '9') digitos++;
    }
    if (pontos > 1 || digitos == 0) return 0;

    errno = 0;
    char *fim = NULL;
    double v = strtod(limpo, &fim);
    if (errno != 0 || *fim != '\0' || !isfinite(v)) return 0;
    if (v < min || v > max) return 0;
    if (saida) *saida = v;
    return 1;
}

int ler_sim_nao(const char *txt, int *saida) {
    if (!txt) return 0;
    char buf[16];
    aparar(txt, buf, sizeof(buf));
    for (char *p = buf; *p; p++)
        if (*p >= 'A' && *p <= 'Z') *p = (char)(*p + 32);

    if (!strcmp(buf, "s") || !strcmp(buf, "sim") || !strcmp(buf, "1")) { if (saida) *saida = 1; return 1; }
    if (!strcmp(buf, "n") || !strcmp(buf, "nao") || !strcmp(buf, "não") || !strcmp(buf, "0")) { if (saida) *saida = 0; return 1; }
    return 0;
}

/* ---------- Formatação ---------- */

void formatar_cnpj(const char *d, char *saida, size_t tam) {
    if (d && strlen(d) == 14)
        snprintf(saida, tam, "%.2s.%.3s.%.3s/%.4s-%.2s", d, d + 2, d + 5, d + 8, d + 12);
    else
        snprintf(saida, tam, "%s", d ? d : "");
}

void formatar_telefone(const char *d, char *saida, size_t tam) {
    size_t n = d ? strlen(d) : 0;
    if (n == 11)      snprintf(saida, tam, "(%.2s) %.5s-%.4s", d, d + 2, d + 7);
    else if (n == 10) snprintf(saida, tam, "(%.2s) %.4s-%.4s", d, d + 2, d + 6);
    else              snprintf(saida, tam, "%s", d ? d : "");
}
