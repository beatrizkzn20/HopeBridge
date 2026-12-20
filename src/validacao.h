#ifndef VALIDACAO_H
#define VALIDACAO_H

#include <stddef.h>

/* Funções de validação e conversão de texto. Não dependem do GTK,
 * por isso também são usadas pelo programa de testes (testes/testes.c). */

void remover_formatacao_numerica(const char *entrada, char *saida, size_t tam_max);
int  contar_caracteres_sem_quebras(const char *texto); /* UTF-8; ignora CR/LF */
int  validar_email_estrito(const char *email);
void validar_regras_senha(const char *senha, int *low, int *up, int *num, int *spec);

int  validar_cpf(const char *digitos);       /* exatamente 11 dígitos */
int  validar_cnpj(const char *digitos);      /* exatamente 14 dígitos */
int  validar_telefone(const char *digitos);  /* DDD + 8 ou 9 dígitos */
int  validar_cep(const char *digitos);       /* 8 dígitos */

/* Leitura segura de números: retornam 1 se válido (e dentro do intervalo), 0 se não. */
int  ler_inteiro(const char *txt, long min, long max, long *saida);
int  ler_decimal(const char *txt, double min, double max, double *saida); /* aceita 1500,50 e 1.500,50 */
int  ler_sim_nao(const char *txt, int *saida);                            /* s/sim/1 -> 1 ; n/nao/0 -> 0 */

/* Formatação para exibição */
void formatar_cnpj(const char *digitos, char *saida, size_t tam);
void formatar_telefone(const char *digitos, char *saida, size_t tam);

#endif
