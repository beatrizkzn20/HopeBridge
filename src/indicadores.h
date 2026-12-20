#ifndef INDICADORES_H
#define INDICADORES_H

#include <stddef.h>

/* Utilitários de apresentação e validação usados pelo sistema de doações. */
int validar_valor_doacao(double valor, char *erro, size_t tam_erro);
void formatar_moeda(double valor, char *saida, size_t tam); /* R$ 1.234,56 */

extern const char *TEXTO_ETICA;

#endif
