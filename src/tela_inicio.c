#include "tela_inicio.h"
#include "login.h"
#include "cad_doador.h"
#include "cad_ong.h"
#include "home_doador.h"
#include "home_ong.h"
#include "utils.h"
#include "db.h"
#include <string.h>

extern GtkWidget *window;
static GtkWidget *stack;

static void add_css(GtkWidget *w, const char *classe) {
    if (w && classe) gtk_style_context_add_class(gtk_widget_get_style_context(w), classe);
}

void navegar_para(const char *nome_tela, gpointer data) {
    if (stack && nome_tela) {
        gtk_stack_set_visible_child_name(GTK_STACK(stack), nome_tela);
    }
}

void exibir_home(int is_ong, int id, const char *nome) {
    if (!stack) return;
    const char *nome_tela = is_ong ? "home_ong" : "home_doador";
    DIAG("exibir_home: inicio (%s, id=%d)", nome_tela, id);

    GtkWidget *old_page = gtk_stack_get_child_by_name(GTK_STACK(stack), nome_tela);
    if (old_page) {
        DIAG("exibir_home: destruindo tela anterior");
        gtk_widget_destroy(old_page);
    }
    DIAG("exibir_home: montando tela nova");
    GtkWidget *nova_home = is_ong ? build_tela_home_ong(id, nome) : build_tela_home_doador(id, nome);
    DIAG("exibir_home: tela montada, adicionando ao stack");
    gtk_stack_add_named(GTK_STACK(stack), nova_home, nome_tela);
    gtk_widget_show_all(nova_home);
    DIAG("exibir_home: navegando");
    navegar_para(nome_tela, NULL);
    DIAG("exibir_home: fim");
}

static void on_btn_clicked(GtkButton *button, gpointer user_data) {
    const char *tela = (const char *)user_data;
    navegar_para(tela, NULL);
}

GtkWidget* build_tela_inicio(void) {
    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    gtk_widget_set_valign(vbox, GTK_ALIGN_CENTER);
    gtk_widget_set_halign(vbox, GTK_ALIGN_CENTER);
    gtk_container_set_border_width(GTK_CONTAINER(vbox), 34);

    GtkWidget *marca = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 18);
    gtk_widget_set_halign(marca, GTK_ALIGN_CENTER);
    gtk_box_pack_start(GTK_BOX(marca), criar_logo_hopebridge(118), FALSE, FALSE, 0);
    GtkWidget *coluna_marca = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
    gtk_widget_set_valign(coluna_marca, GTK_ALIGN_CENTER);
    GtkWidget *titulo = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(titulo), "<span foreground=\"#13bfae\">Hope</span><span foreground=\"#1677e8\">Bridge</span>");
    gtk_style_context_add_class(gtk_widget_get_style_context(titulo), "home-brand-title");
    gtk_widget_set_halign(titulo, GTK_ALIGN_START);
    GtkWidget *tipo = gtk_label_new("Sistema de Doações para ONGs");
    gtk_label_set_xalign(GTK_LABEL(tipo), 0.0f);
    gtk_style_context_add_class(gtk_widget_get_style_context(tipo), "page-subtitle");
    gtk_box_pack_start(GTK_BOX(coluna_marca), titulo, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(coluna_marca), tipo, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(marca), coluna_marca, FALSE, FALSE, 0);

    GtkWidget *slogan = gtk_label_new("Conectando quem quer ajudar a quem precisa de apoio");
    gtk_label_set_line_wrap(GTK_LABEL(slogan), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(slogan), 60);
    gtk_widget_set_halign(slogan, GTK_ALIGN_CENTER);
    gtk_style_context_add_class(gtk_widget_get_style_context(slogan), "home-slogan");
    GtkWidget *sub = gtk_label_new("Explore organizações, conheça suas causas e acompanhe as contribuições registradas.");
    gtk_label_set_line_wrap(GTK_LABEL(sub), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(sub), 78);
    gtk_widget_set_size_request(sub, 440, -1);
    gtk_widget_set_halign(sub, GTK_ALIGN_CENTER);
    add_css(sub, "page-subtitle");

    GtkWidget *btn_login = gtk_button_new_with_label("Entrar");
    add_css(btn_login, "primary-button");
    GtkWidget *btn_cad = gtk_button_new_with_label("Cadastrar-se");
    gtk_widget_set_size_request(btn_login, 230, 42);
    gtk_widget_set_size_request(btn_cad, 230, 42);
    gtk_widget_set_halign(btn_login, GTK_ALIGN_CENTER);
    gtk_widget_set_halign(btn_cad, GTK_ALIGN_CENTER);

    g_signal_connect_data(btn_login, "clicked", G_CALLBACK(on_btn_clicked), "login_unificado", NULL, 0);
    g_signal_connect_data(btn_cad, "clicked", G_CALLBACK(on_btn_clicked), "selecionar_tipo_cad", NULL, 0);

    gtk_box_pack_start(GTK_BOX(vbox), marca, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), slogan, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), sub, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), btn_login, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), btn_cad, FALSE, FALSE, 0);
    return vbox;
}

GtkWidget* build_tela_selecao_login(void) {
    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 15);
    gtk_widget_set_valign(vbox, GTK_ALIGN_CENTER);
    gtk_widget_set_halign(vbox, GTK_ALIGN_CENTER);
    GtkWidget *lbl = gtk_label_new("Informe seu e-mail e senha. O sistema identificará automaticamente seu perfil.");
    gtk_label_set_line_wrap(GTK_LABEL(lbl), TRUE);
    GtkWidget *btn = gtk_button_new_with_label("Continuar para login");
    g_signal_connect_data(btn, "clicked", G_CALLBACK(on_btn_clicked), "login_unificado", NULL, 0);
    gtk_box_pack_start(GTK_BOX(vbox), lbl, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), btn, FALSE, FALSE, 0);
    return criar_cabecalho_com_voltar("tela_inicio", vbox);
}

GtkWidget* build_tela_selecao_cad(void) {
    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 15);
    gtk_widget_set_valign(vbox, GTK_ALIGN_CENTER);
    gtk_widget_set_halign(vbox, GTK_ALIGN_CENTER);

    GtkWidget *btn_doador = gtk_button_new_with_label("Cadastrar Doador");
    GtkWidget *btn_ong = gtk_button_new_with_label("Cadastrar ONG");

    g_signal_connect_data(btn_doador, "clicked", G_CALLBACK(on_btn_clicked), "cad_doador", NULL, 0);
    g_signal_connect_data(btn_ong, "clicked", G_CALLBACK(on_btn_clicked), "cad_ong", NULL, 0);

    gtk_box_pack_start(GTK_BOX(vbox), btn_doador, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), btn_ong, FALSE, FALSE, 0);

    return criar_cabecalho_com_voltar("tela_inicio", vbox);
}

void inicializar_gerenciador_telas(GtkWidget *window_ref) {
    window = window_ref;
    stack = gtk_stack_new();

    gtk_stack_add_named(GTK_STACK(stack), build_tela_inicio(), "tela_inicio");
    gtk_stack_add_named(GTK_STACK(stack), build_tela_selecao_login(), "selecionar_tipo_login");
    gtk_stack_add_named(GTK_STACK(stack), build_tela_selecao_cad(), "selecionar_tipo_cad");
    gtk_stack_add_named(GTK_STACK(stack), build_tela_login(-1), "login_unificado");
    gtk_stack_add_named(GTK_STACK(stack), build_tela_cad_doador(), "cad_doador");
    gtk_stack_add_named(GTK_STACK(stack), build_tela_cad_ong(), "cad_ong");


    gtk_container_add(GTK_CONTAINER(window), stack);
    gtk_widget_show_all(window);

    /* Para a demonstração, sempre iniciar na tela inicial.
     * Não restaurar sessão automaticamente: se uma tela interna falhar, o banco
     * continua preservado e o aplicativo pode ser aberto novamente sem apagar dados. */
    db_encerrar_sessao();
}
