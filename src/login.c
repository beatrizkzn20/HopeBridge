#include "login.h"
#include "utils.h"
#include "tela_inicio.h"
#include "db.h"
#include <string.h>

/* Login unificado: o perfil é determinado pela conta persistida, sem escolha manual. */
typedef struct {
    int        is_ong;
    GtkWidget *entry_user;
    GtkWidget *entry_pass;
} ContextoLogin;

static void on_criar_conta_clicked(GtkButton *button, gpointer user_data) {
    navegar_para("selecionar_tipo_cad", NULL);
}

static void on_entrar_clicked(GtkWidget *origem, gpointer user_data) {
    ContextoLogin *ctx = (ContextoLogin *)user_data;
    const char *entrada = gtk_entry_get_text(GTK_ENTRY(ctx->entry_user));
    const char *senha   = gtk_entry_get_text(GTK_ENTRY(ctx->entry_pass));

    if (strlen(entrada) == 0 || strlen(senha) == 0) {
        mostrar_mensagem(GTK_MESSAGE_ERROR, "Preencha o e-mail e a senha.");
        return;
    }
    if (!strchr(entrada, '@')) {
        mostrar_mensagem(GTK_MESSAGE_ERROR, "Informe o e-mail usado no cadastro.");
        return;
    }

    int id = 0, is_ong = 0;
    char nome[160] = "";
    int autenticou = 0;
    if (ctx->is_ong < 0) {
        /* O perfil vem da conta armazenada, não de uma escolha na tela de login. */
        if (db_autenticar(1, entrada, senha, &id, nome, sizeof(nome))) {
            is_ong = 1;
            autenticou = 1;
        } else if (db_autenticar(0, entrada, senha, &id, nome, sizeof(nome))) {
            is_ong = 0;
            autenticou = 1;
        }
    } else {
        is_ong = ctx->is_ong;
        autenticou = db_autenticar(is_ong, entrada, senha, &id, nome, sizeof(nome));
    }

    if (autenticou) {
        db_salvar_sessao(is_ong, id);
        gtk_entry_set_text(GTK_ENTRY(ctx->entry_user), "");
        gtk_entry_set_text(GTK_ENTRY(ctx->entry_pass), "");
        exibir_home(is_ong, id, nome);
        return;
    }
    mostrar_mensagem(GTK_MESSAGE_ERROR, "Credenciais inválidas. Confira o e-mail e a senha e tente novamente.");
}

GtkWidget* build_tela_login(int is_ong) {
    ContextoLogin *ctx = g_new0(ContextoLogin, 1);
    ctx->is_ong = is_ong;

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_valign(vbox, GTK_ALIGN_CENTER);
    gtk_widget_set_halign(vbox, GTK_ALIGN_CENTER);

    GtkWidget *lbl_title = gtk_label_new(is_ong < 0 ? "Entrar na plataforma" : (is_ong ? "Login - ONG" : "Login - Doador"));

    ctx->entry_user = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(ctx->entry_user), "E-mail cadastrado");

    ctx->entry_pass = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(ctx->entry_pass), "Digite sua senha");
    gtk_entry_set_visibility(GTK_ENTRY(ctx->entry_pass), FALSE);

    GtkWidget *chk_show = gtk_check_button_new_with_label("Exibir Senha");
    g_signal_connect(chk_show, "toggled", G_CALLBACK(toggle_password_visibility), ctx->entry_pass);

    GtkWidget *btn_ok = gtk_button_new_with_label("Entrar");
    g_signal_connect(btn_ok, "clicked", G_CALLBACK(on_entrar_clicked), ctx);
    g_signal_connect(ctx->entry_pass, "activate", G_CALLBACK(on_entrar_clicked), ctx);   /* tecla Enter */
    GtkWidget *btn_cadastro = gtk_button_new_with_label("Ainda não tem conta? Cadastre-se");
    g_signal_connect(btn_cadastro, "clicked", G_CALLBACK(on_criar_conta_clicked), NULL);

    gtk_box_pack_start(GTK_BOX(vbox), lbl_title, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), ctx->entry_user, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), ctx->entry_pass, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), chk_show, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), btn_ok, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), btn_cadastro, FALSE, FALSE, 0);

    return criar_cabecalho_com_voltar(is_ong < 0 ? "tela_inicio" : "selecionar_tipo_login", vbox);
}
