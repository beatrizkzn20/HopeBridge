#ifndef LOGIN_H
#define LOGIN_H

#include <gtk/gtk.h>

/* Construtor das telas de login (is_ong = 1 para ONG, is_ong = 0 para Doador) */
GtkWidget* build_tela_login(int is_ong);

#endif