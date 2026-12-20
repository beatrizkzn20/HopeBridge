#include "cad_doador.h"
#include "tela_inicio.h"
#include "utils.h"
#include "db.h"
#include <string.h>

static GtkWidget *doador_entry_nome;
static GtkWidget *doador_entry_doc;
static GtkWidget *doador_entry_email;
static GtkWidget *doador_entry_tel;
static GtkWidget *doador_entry_pass;
static GtkWidget *doador_entry_pass_confirm;
static GtkWidget *doador_combo_tipo;

static GtkWidget *doador_req_len, *doador_req_low, *doador_req_up, *doador_req_num, *doador_req_spec;

static void on_tipo_doador_changed(GtkComboBox *widget, gpointer user_data) {
    int active = gtk_combo_box_get_active(widget);
    g_signal_handlers_disconnect_by_func(doador_entry_doc, (gpointer)aplicar_mascara_cpf, NULL);
    g_signal_handlers_disconnect_by_func(doador_entry_doc, (gpointer)aplicar_mascara_cnpj, NULL);

    gtk_entry_set_text(GTK_ENTRY(doador_entry_doc), "");

    if (active == 0) {
        gtk_entry_set_placeholder_text(GTK_ENTRY(doador_entry_doc), "123.456.789-00");
        g_signal_connect(doador_entry_doc, "changed", G_CALLBACK(aplicar_mascara_cpf), NULL);
    } else {
        gtk_entry_set_placeholder_text(GTK_ENTRY(doador_entry_doc), "12.345.678/0001-90");
        g_signal_connect(doador_entry_doc, "changed", G_CALLBACK(aplicar_mascara_cnpj), NULL);
    }
}

static void on_doador_senha_changed(GtkEditable *editable, gpointer user_data) {
    const char *p1 = gtk_entry_get_text(GTK_ENTRY(doador_entry_pass));
    int low = 0, up = 0, num = 0, spec = 0;
    validar_regras_senha(p1, &low, &up, &num, &spec);
    int len_ok = (strlen(p1) >= 8);

    atualizar_label_status(doador_req_len, len_ok, "Mínimo 8 caracteres");
    atualizar_label_status(doador_req_low, low, "Letra minúscula");
    atualizar_label_status(doador_req_up, up, "Letra maiúscula");
    atualizar_label_status(doador_req_num, num, "Número");
    atualizar_label_status(doador_req_spec, spec, "Caractere especial");
}

static void limpar_form_doador(void) {
    gtk_entry_set_text(GTK_ENTRY(doador_entry_nome), "");
    gtk_entry_set_text(GTK_ENTRY(doador_entry_doc), "");
    gtk_entry_set_text(GTK_ENTRY(doador_entry_email), "");
    gtk_entry_set_text(GTK_ENTRY(doador_entry_tel), "");
    gtk_entry_set_text(GTK_ENTRY(doador_entry_pass), "");
    gtk_entry_set_text(GTK_ENTRY(doador_entry_pass_confirm), "");
}

static void on_doador_proximo_clicked(GtkButton *button, gpointer user_data) {
    const char *nome = gtk_entry_get_text(GTK_ENTRY(doador_entry_nome));
    const char *doc = gtk_entry_get_text(GTK_ENTRY(doador_entry_doc));
    const char *email = gtk_entry_get_text(GTK_ENTRY(doador_entry_email));
    const char *tel = gtk_entry_get_text(GTK_ENTRY(doador_entry_tel));
    const char *p1 = gtk_entry_get_text(GTK_ENTRY(doador_entry_pass));
    const char *p2 = gtk_entry_get_text(GTK_ENTRY(doador_entry_pass_confirm));
    int eh_cpf = (gtk_combo_box_get_active(GTK_COMBO_BOX(doador_combo_tipo)) == 0);

    char doc_limpo[24], tel_limpo[24];
    remover_formatacao_numerica(doc, doc_limpo, sizeof(doc_limpo));
    remover_formatacao_numerica(tel, tel_limpo, sizeof(tel_limpo));

    int low = 0, up = 0, num = 0, spec = 0;
    validar_regras_senha(p1, &low, &up, &num, &spec);

    const char *problema = NULL;
    if (strlen(nome) == 0 || strlen(doc) == 0 || strlen(email) == 0 || strlen(tel) == 0)
        problema = "Preencha todos os campos obrigatórios.";
    else if (strlen(nome) < 3 || strlen(nome) > 120)
        problema = "O nome deve ter entre 3 e 120 caracteres.";
    else if (eh_cpf && !validar_cpf(doc_limpo))
        problema = "CPF deve conter exatamente 11 dígitos numéricos (os dígitos verificadores não são conferidos).";
    else if (!eh_cpf && !validar_cnpj(doc_limpo))
        problema = "CNPJ deve conter exatamente 14 dígitos numéricos (os dígitos verificadores não são conferidos).";
    else if (!validar_email_estrito(email))
        problema = "O e-mail informado é inválido ou contém caracteres não permitidos.";
    else if (!validar_telefone(tel_limpo))
        problema = "Telefone inválido. Informe DDD + número, ex.: (81) 99999-8888.";
    else if (!(strlen(p1) >= 8 && low && up && num && spec))
        problema = "Verifique os critérios da senha.";
    else if (strcmp(p1, p2) != 0)
        problema = "A confirmação de senha não é igual à senha.";

    if (problema) { mostrar_mensagem(GTK_MESSAGE_ERROR, problema); return; }

    DoadorInfo d;
    memset(&d, 0, sizeof(d));
    snprintf(d.nome, sizeof(d.nome), "%s", nome);
    snprintf(d.tipo, sizeof(d.tipo), "%s", eh_cpf ? "Pessoa Física (CPF)" : "Pessoa Jurídica (CNPJ)");
    snprintf(d.documento, sizeof(d.documento), "%s", doc_limpo);
    snprintf(d.email, sizeof(d.email), "%s", email);
    snprintf(d.telefone, sizeof(d.telefone), "%s", tel_limpo);

    DIAG("cad_doador: gravando no banco");
    char erro[200];
    int id = db_inserir_doador(&d, p1, erro, sizeof(erro));
    if (id <= 0) { mostrar_mensagem(GTK_MESSAGE_ERROR, erro); return; }   /* só avisa "sucesso" se realmente gravou */

    DIAG("cad_doador: gravado id=%d; retornando para login", id);
    limpar_form_doador();
    mostrar_mensagem(GTK_MESSAGE_INFO,
                     "Doador cadastrado com sucesso! Agora entre usando seu e-mail e senha.");
    navegar_para("login_unificado", NULL);
}

GtkWidget* build_tela_cad_doador(void) {
    GtkWidget *scrolled = gtk_scrolled_window_new(NULL, NULL);

    GtkWidget *vbox_center = gtk_box_new(GTK_ORIENTATION_VERTICAL, 15);
    gtk_container_set_border_width(GTK_CONTAINER(vbox_center), 20);
    gtk_widget_set_valign(vbox_center, GTK_ALIGN_CENTER);
    gtk_widget_set_halign(vbox_center, GTK_ALIGN_CENTER);
    gtk_widget_set_size_request(vbox_center, 480, -1);

    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 10);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 12);

    doador_combo_tipo = gtk_combo_box_text_new();
    gtk_widget_set_hexpand(doador_combo_tipo, TRUE);
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(doador_combo_tipo), "Pessoa Física (CPF)");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(doador_combo_tipo), "Pessoa Jurídica (CNPJ)");
    gtk_combo_box_set_active(GTK_COMBO_BOX(doador_combo_tipo), 0);
    g_signal_connect(doador_combo_tipo, "changed", G_CALLBACK(on_tipo_doador_changed), NULL);

    doador_entry_nome = gtk_entry_new();
    gtk_widget_set_hexpand(doador_entry_nome, TRUE);
    gtk_entry_set_placeholder_text(GTK_ENTRY(doador_entry_nome), "Nome completo");
    g_signal_connect(doador_entry_nome, "insert-text", G_CALLBACK(aplicar_filtro_apenas_letras), NULL);

    doador_entry_doc = gtk_entry_new();
    gtk_widget_set_hexpand(doador_entry_doc, TRUE);
    gtk_entry_set_placeholder_text(GTK_ENTRY(doador_entry_doc), "123.456.789-00");
    g_signal_connect(doador_entry_doc, "changed", G_CALLBACK(aplicar_mascara_cpf), NULL);

    doador_entry_email = gtk_entry_new();
    gtk_widget_set_hexpand(doador_entry_email, TRUE);
    gtk_entry_set_placeholder_text(GTK_ENTRY(doador_entry_email), "joao@email.com");

    doador_entry_tel = gtk_entry_new();
    gtk_widget_set_hexpand(doador_entry_tel, TRUE);
    gtk_entry_set_placeholder_text(GTK_ENTRY(doador_entry_tel), "(81) 99999-8888");
    g_signal_connect(doador_entry_tel, "changed", G_CALLBACK(aplicar_mascara_telefone), NULL);

    GtkWidget *lbl_tipo = gtk_label_new("Tipo de Pessoa:"); gtk_label_set_xalign(GTK_LABEL(lbl_tipo), 1.0);
    GtkWidget *lbl_nome = gtk_label_new("Nome:"); gtk_label_set_xalign(GTK_LABEL(lbl_nome), 1.0);
    GtkWidget *lbl_doc = gtk_label_new("Documento:"); gtk_label_set_xalign(GTK_LABEL(lbl_doc), 1.0);
    GtkWidget *lbl_email = gtk_label_new("E-mail:"); gtk_label_set_xalign(GTK_LABEL(lbl_email), 1.0);
    GtkWidget *lbl_tel = gtk_label_new("Telefone:"); gtk_label_set_xalign(GTK_LABEL(lbl_tel), 1.0);

    gtk_grid_attach(GTK_GRID(grid), lbl_tipo, 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), doador_combo_tipo, 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), lbl_nome, 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), doador_entry_nome, 1, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), lbl_doc, 0, 2, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), doador_entry_doc, 1, 2, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), lbl_email, 0, 3, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), doador_entry_email, 1, 3, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), lbl_tel, 0, 4, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), doador_entry_tel, 1, 4, 1, 1);

    gtk_box_pack_start(GTK_BOX(vbox_center), grid, FALSE, FALSE, 0);

    doador_entry_pass = gtk_entry_new();
    gtk_widget_set_hexpand(doador_entry_pass, TRUE);
    gtk_entry_set_visibility(GTK_ENTRY(doador_entry_pass), FALSE);
    gtk_entry_set_placeholder_text(GTK_ENTRY(doador_entry_pass), "Digite sua senha");
    g_signal_connect(doador_entry_pass, "changed", G_CALLBACK(on_doador_senha_changed), NULL);

    doador_entry_pass_confirm = gtk_entry_new();
    gtk_widget_set_hexpand(doador_entry_pass_confirm, TRUE);
    gtk_entry_set_visibility(GTK_ENTRY(doador_entry_pass_confirm), FALSE);
    gtk_entry_set_placeholder_text(GTK_ENTRY(doador_entry_pass_confirm), "Confirme sua senha");

    GtkWidget *grid_pass = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid_pass), 8);
    gtk_grid_set_column_spacing(GTK_GRID(grid_pass), 12);

    GtkWidget *lbl_pass = gtk_label_new("Senha:"); gtk_label_set_xalign(GTK_LABEL(lbl_pass), 1.0);
    GtkWidget *lbl_pass_confirm = gtk_label_new("Confirmar Senha:"); gtk_label_set_xalign(GTK_LABEL(lbl_pass_confirm), 1.0);
    GtkWidget *chk_show_pass = gtk_check_button_new_with_label("Mostrar");
    GtkWidget *chk_show_confirm = gtk_check_button_new_with_label("Mostrar");
    g_signal_connect(chk_show_pass, "toggled", G_CALLBACK(toggle_password_visibility), doador_entry_pass);
    g_signal_connect(chk_show_confirm, "toggled", G_CALLBACK(toggle_password_visibility), doador_entry_pass_confirm);
    GtkWidget *linha_pass = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *linha_confirm = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(linha_pass), doador_entry_pass, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(linha_pass), chk_show_pass, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(linha_confirm), doador_entry_pass_confirm, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(linha_confirm), chk_show_confirm, FALSE, FALSE, 0);

    GtkWidget *vbox_reqs = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_widget_set_halign(vbox_reqs, GTK_ALIGN_CENTER);
    doador_req_len = gtk_label_new("❌ Mínimo 8 caracteres");
    doador_req_low = gtk_label_new("❌ Letra minúscula");
    doador_req_up = gtk_label_new("❌ Letra maiúscula");
    doador_req_num = gtk_label_new("❌ Número");
    doador_req_spec = gtk_label_new("❌ Caractere especial");
    gtk_box_pack_start(GTK_BOX(vbox_reqs), doador_req_len, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox_reqs), doador_req_low, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox_reqs), doador_req_up, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox_reqs), doador_req_num, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox_reqs), doador_req_spec, FALSE, FALSE, 0);

    gtk_grid_attach(GTK_GRID(grid_pass), lbl_pass, 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid_pass), linha_pass, 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid_pass), vbox_reqs, 0, 1, 2, 1);
    gtk_grid_attach(GTK_GRID(grid_pass), lbl_pass_confirm, 0, 2, 1, 1);
    gtk_grid_attach(GTK_GRID(grid_pass), linha_confirm, 1, 2, 1, 1);
    gtk_box_pack_start(GTK_BOX(vbox_center), grid_pass, FALSE, FALSE, 0);

    GtkWidget *btn_cadastrar = gtk_button_new_with_label("Cadastrar");
    gtk_widget_set_halign(btn_cadastrar, GTK_ALIGN_CENTER);
    g_signal_connect(btn_cadastrar, "clicked", G_CALLBACK(on_doador_proximo_clicked), NULL);
    gtk_box_pack_start(GTK_BOX(vbox_center), btn_cadastrar, FALSE, FALSE, 0);

    gtk_container_add(GTK_CONTAINER(scrolled), vbox_center);
    return criar_cabecalho_com_voltar("selecionar_tipo_cad", scrolled);
}