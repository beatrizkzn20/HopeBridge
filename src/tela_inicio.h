#ifndef TELA_INICIO_H
#define TELA_INICIO_H

#include <gtk/gtk.h>

void navegar_para(const char *nome_tela, gpointer data);
void exibir_home(int is_ong, int id, const char *nome);

GtkWidget* build_tela_inicio(void);
GtkWidget* build_tela_selecao_login(void);
GtkWidget* build_tela_selecao_cad(void);
void inicializar_gerenciador_telas(GtkWidget *window_ref);

#endif