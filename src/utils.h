#ifndef UTILS_H
#define UTILS_H

#include <gtk/gtk.h>
#include "validacao.h"

GtkWidget* criar_cabecalho_com_voltar(const char *tela_destino, GtkWidget *conteudo_centro);

/* Validação e Restrições de Texto */
void aplicar_filtro_apenas_letras(GtkEditable *editable, const char *text, int length, int *position, gpointer user_data);

/* Máscaras Numéricas com Controle Preciso de Cursor */
void aplicar_mascara_cpf(GtkEditable *editable, gpointer user_data);
void aplicar_mascara_cnpj(GtkEditable *editable, gpointer user_data);
void aplicar_mascara_telefone(GtkEditable *editable, gpointer user_data);
void aplicar_mascara_cep(GtkEditable *editable, gpointer user_data);
void aplicar_mascara_agencia(GtkEditable *editable, gpointer user_data);
void aplicar_mascara_conta(GtkEditable *editable, gpointer user_data);
void aplicar_mascara_numeros(GtkEditable *editable, gpointer user_data);

/* Utilitários de Senha e Formatação */
void toggle_password_visibility(GtkToggleButton *button, gpointer user_data);
void atualizar_label_status(GtkWidget *label, int ok, const char *texto);

/* Diagnóstico: imprime no terminal por onde o programa passou (remover depois de resolver o travamento) */
#include <stdio.h>
#define DIAG(...) do { fprintf(stderr, "[diag] " __VA_ARGS__); fputc('\n', stderr); fflush(stderr); } while (0)

/* Componentes de interface reutilizáveis */
void       mostrar_mensagem(GtkMessageType tipo, const char *texto);
int        confirmar_acao(const char *texto);
GtkWidget* criar_caixa_texto(GtkWidget **textview_out, int altura_min);
void       definir_texto(GtkWidget *textview, const char *texto);
void       configurar_contador_texto(GtkWidget *textview, GtkWidget *contador, int limite);
GtkWidget* criar_logo_hopebridge(int tamanho);
char*      ler_texto_view(GtkWidget *textview);                 /* liberar com g_free */
GtkWidget* criar_titulo_pagina(const char *texto);
GtkWidget* criar_pagina(const char *titulo, GtkWidget *conteudo);
GtkWidget* criar_pagina_etica(void);
void       exibir_fotos_ong(GtkWidget *caixa, int ong_id, int lado);

#endif