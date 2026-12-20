#ifndef SEGURANCA_H
#define SEGURANCA_H

#include <stddef.h>

/* Hash versionado PBKDF2-HMAC-SHA-256 + sal aleatório do sistema.
 * hash_senha retorna 1 em sucesso e 0 se falhar; saída exige 128 bytes.
 * verificar_senha também reconhece o formato legado para permitir migração. */
void seguranca_iniciar(void);
int hash_senha(const char *senha, char *saida, size_t tam);
int verificar_senha(const char *senha, const char *armazenado);
int hash_senha_precisa_atualizacao(const char *armazenado);

#endif
