#include "cad_ong.h"
#include "tela_inicio.h"
#include "utils.h"
#include "db.h"
#include <string.h>
#include <glib/gstdio.h>

static GtkWidget *ong_entry_razao, *ong_entry_cnpj, *ong_entry_cat, *ong_entry_email, *ong_entry_tel;
static GtkWidget *ong_entry_cep, *ong_entry_endereco, *ong_entry_desc;
static GtkWidget *ong_entry_pix, *ong_entry_banco, *ong_entry_agencia, *ong_entry_conta;
static GtkWidget *ong_lbl_fotos_status;
static GtkWidget *ong_lbl_desc_count;
static GtkWidget *ong_box_preview_fotos;
static GtkWidget *ong_notebook;
static GSList *ong_lista_fotos = NULL;
static GtkWidget *ong_entry_pass, *ong_entry_pass_confirm;
static GtkWidget *ong_req_len, *ong_req_low, *ong_req_up, *ong_req_num, *ong_req_spec;

extern GtkWidget *window;

static void on_ong_senha_changed(GtkEditable *editable, gpointer user_data) {
    const char *p1 = gtk_entry_get_text(GTK_ENTRY(ong_entry_pass));
    int low = 0, up = 0, num = 0, spec = 0;
    validar_regras_senha(p1, &low, &up, &num, &spec);
    int len_ok = (strlen(p1) >= 8);

    atualizar_label_status(ong_req_len, len_ok, "Mínimo 8 caracteres");
    atualizar_label_status(ong_req_low, low, "Mínimo uma letra minúscula");
    atualizar_label_status(ong_req_up, up, "Mínimo uma letra maiúscula");
    atualizar_label_status(ong_req_num, num, "Mínimo um número");
    atualizar_label_status(ong_req_spec, spec, "Mínimo um caractere especial");
}

static void limpar_preview_fotos(void) {
    if (ong_box_preview_fotos)
        gtk_container_foreach(GTK_CONTAINER(ong_box_preview_fotos), (GtkCallback)gtk_widget_destroy, NULL);
}

static void atualizar_preview_fotos(void) {
    limpar_preview_fotos();
    if (!ong_box_preview_fotos) return;
    for (GSList *l = ong_lista_fotos; l; l = l->next) {
        const char *arquivo = (const char *)l->data;
        GError *erro = NULL;
        GdkPixbuf *pb = gdk_pixbuf_new_from_file_at_scale(arquivo, 96, 84, TRUE, &erro);
        if (!pb) { if (erro) g_error_free(erro); continue; }
        GtkWidget *item = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
        GtkWidget *imagem = gtk_image_new_from_pixbuf(pb);
        g_object_unref(pb);
        char *nome = g_path_get_basename(arquivo);
        GtkWidget *rotulo = gtk_label_new(nome ? nome : "Imagem selecionada");
        gtk_label_set_line_wrap(GTK_LABEL(rotulo), TRUE);
        gtk_label_set_max_width_chars(GTK_LABEL(rotulo), 14);
        gtk_box_pack_start(GTK_BOX(item), imagem, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(item), rotulo, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(ong_box_preview_fotos), item, FALSE, FALSE, 4);
        g_free(nome);
    }
    gtk_widget_show_all(ong_box_preview_fotos);
}

static void on_selecionar_fotos_clicked(GtkButton *btn, gpointer user_data) {
    GtkWidget *dialog = gtk_file_chooser_dialog_new("Selecione as fotos da ONG (Mínimo 2)",
                                                    GTK_WINDOW(window), GTK_FILE_CHOOSER_ACTION_OPEN,
                                                    "_Cancelar", GTK_RESPONSE_CANCEL,
                                                    "_Abrir", GTK_RESPONSE_ACCEPT, NULL);
    gtk_file_chooser_set_select_multiple(GTK_FILE_CHOOSER(dialog), TRUE);

    GtkFileFilter *filtro = gtk_file_filter_new();
    gtk_file_filter_set_name(filtro, "Imagens");
    gtk_file_filter_add_pixbuf_formats(filtro);
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(dialog), filtro);

    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
        GSList *lista = gtk_file_chooser_get_filenames(GTK_FILE_CHOOSER(dialog));
        int invalida = 0;
        for (GSList *l = lista; l; l = l->next)
            if (!gdk_pixbuf_get_file_info((const char *)l->data, NULL, NULL)) invalida = 1;

        if (invalida) {
            g_slist_free_full(lista, g_free);
            gtk_label_set_text(GTK_LABEL(ong_lbl_fotos_status), "❌ Algum arquivo não é uma imagem válida.");
        } else if (g_slist_length(lista) > MAX_FOTOS) {
            g_slist_free_full(lista, g_free);
            gtk_label_set_text(GTK_LABEL(ong_lbl_fotos_status), "❌ Selecione no máximo 10 fotos.");
        } else {
            if (ong_lista_fotos) { g_slist_free_full(ong_lista_fotos, g_free); ong_lista_fotos = NULL; }
            ong_lista_fotos = lista;
            atualizar_preview_fotos();
            guint qtd = g_slist_length(ong_lista_fotos);
            char msg[128];
            snprintf(msg, sizeof(msg), qtd >= 2 ? "✅ %u fotos selecionadas com sucesso!" : "❌ Selecione no mínimo 2 fotos.", qtd);
            gtk_label_set_text(GTK_LABEL(ong_lbl_fotos_status), msg);
        }
    }
    gtk_widget_destroy(dialog);
}

/* Copia a foto escolhida para a pasta "fotos" do programa e devolve o caminho relativo */
static int copiar_foto_para_app(const char *origem, int ong_id, int idx, char *rel, size_t tam, char **destino_completo) {
    char ext[12] = ".img";
    const char *ponto = strrchr(origem, '.');
    if (ponto && strlen(ponto) < 8) {
        snprintf(ext, sizeof(ext), "%s", ponto);
        for (char *p = ext; *p; p++) if (*p >= 'A' && *p <= 'Z') *p = (char)(*p + 32);
    }
    char *pasta = g_build_filename(db_pasta_app(), "fotos", NULL);
    g_mkdir_with_parents(pasta, 0755);
    g_free(pasta);

    snprintf(rel, tam, "fotos/ong%d_%d%s", ong_id, idx, ext);
    *destino_completo = g_build_filename(db_pasta_app(), rel, NULL);

    GFile *src = g_file_new_for_path(origem);
    GFile *dst = g_file_new_for_path(*destino_completo);
    gboolean ok = g_file_copy(src, dst, G_FILE_COPY_OVERWRITE, NULL, NULL, NULL, NULL);
    g_object_unref(src);
    g_object_unref(dst);
    return ok;
}

static void limpar_form_ong(void) {
    GtkWidget *campos[] = { ong_entry_razao, ong_entry_cnpj, ong_entry_cat, ong_entry_email, ong_entry_tel,
                            ong_entry_cep, ong_entry_endereco, ong_entry_pix, ong_entry_banco,
                            ong_entry_agencia, ong_entry_conta, ong_entry_pass, ong_entry_pass_confirm };
    for (size_t i = 0; i < sizeof(campos) / sizeof(campos[0]); i++) gtk_entry_set_text(GTK_ENTRY(campos[i]), "");
    definir_texto(ong_entry_desc, "");
    if (ong_lista_fotos) { g_slist_free_full(ong_lista_fotos, g_free); ong_lista_fotos = NULL; }
    limpar_preview_fotos();
    gtk_label_set_text(GTK_LABEL(ong_lbl_fotos_status), "❌ Nenhuma foto selecionada");
}

static void on_cadastrar_ong_clicked(GtkButton *btn, gpointer user_data) {
    const char *razao = gtk_entry_get_text(GTK_ENTRY(ong_entry_razao));
    const char *cnpj = gtk_entry_get_text(GTK_ENTRY(ong_entry_cnpj));
    const char *cat = gtk_entry_get_text(GTK_ENTRY(ong_entry_cat));
    const char *email = gtk_entry_get_text(GTK_ENTRY(ong_entry_email));
    const char *tel = gtk_entry_get_text(GTK_ENTRY(ong_entry_tel));
    const char *cep = gtk_entry_get_text(GTK_ENTRY(ong_entry_cep));
    const char *end = gtk_entry_get_text(GTK_ENTRY(ong_entry_endereco));
    char *desc = ler_texto_view(ong_entry_desc);
    const char *pix = gtk_entry_get_text(GTK_ENTRY(ong_entry_pix));
    const char *banco = gtk_entry_get_text(GTK_ENTRY(ong_entry_banco));
    const char *agencia = gtk_entry_get_text(GTK_ENTRY(ong_entry_agencia));
    const char *conta = gtk_entry_get_text(GTK_ENTRY(ong_entry_conta));
    const char *p1 = gtk_entry_get_text(GTK_ENTRY(ong_entry_pass));
    const char *p2 = gtk_entry_get_text(GTK_ENTRY(ong_entry_pass_confirm));

    char cnpj_l[24], tel_l[24], cep_l[12], ag_l[12], conta_l[20];
    remover_formatacao_numerica(cnpj, cnpj_l, sizeof(cnpj_l));
    remover_formatacao_numerica(tel, tel_l, sizeof(tel_l));
    remover_formatacao_numerica(cep, cep_l, sizeof(cep_l));
    remover_formatacao_numerica(agencia, ag_l, sizeof(ag_l));
    remover_formatacao_numerica(conta, conta_l, sizeof(conta_l));

    int low = 0, up = 0, num = 0, spec = 0;
    validar_regras_senha(p1, &low, &up, &num, &spec);

    const char *problema = NULL;
    int pagina_erro = -1;
    guint fotos_selecionadas = g_slist_length(ong_lista_fotos);

    if (!*razao || !*cnpj || !*cat || !*email || !*tel) {
        problema = "Preencha todos os campos obrigatórios da aba Informações gerais."; pagina_erro = 0;
    } else if (!*cep || !*end) {
        problema = "Preencha o CEP e o endereço completo na aba Endereço."; pagina_erro = 1;
    } else if (!*desc) {
        problema = "Descreva a história, a missão e as atividades da ONG."; pagina_erro = 2;
    } else if (!*pix || !*banco || !*agencia || !*conta) {
        problema = "Preencha todos os dados bancários e a chave Pix."; pagina_erro = 3;
    } else if (fotos_selecionadas < 2 || fotos_selecionadas > MAX_FOTOS) {
        problema = "Selecione de 2 a 10 fotos válidas na aba Fotos."; pagina_erro = 4;
    } else if (strlen(razao) < 3 || strlen(razao) > 120 || strlen(cat) > 80) {
        problema = "A razão social deve ter de 3 a 120 caracteres e a categoria até 80."; pagina_erro = 0;
    } else if (strlen(end) > 160) {
        problema = "O endereço completo ultrapassou 160 caracteres."; pagina_erro = 1;
    } else if (contar_caracteres_sem_quebras(desc) > 1500) {
        problema = "A história, missão e atividades devem ter no máximo 1.500 caracteres, sem contar quebras de linha."; pagina_erro = 2;
    } else if (strlen(pix) > 80 || strlen(banco) > 80) {
        problema = "A chave Pix e o nome do banco devem ter no máximo 80 caracteres."; pagina_erro = 3;
    } else if (!validar_cnpj(cnpj_l)) {
        problema = "CNPJ deve conter exatamente 14 dígitos numéricos (os dígitos verificadores não são conferidos)."; pagina_erro = 0;
    } else if (!validar_email_estrito(email)) {
        problema = "O e-mail informado é inválido ou contém caracteres não permitidos."; pagina_erro = 0;
    } else if (!validar_telefone(tel_l)) {
        problema = "Telefone inválido. Informe DDD + número, ex.: (81) 99999-8888."; pagina_erro = 0;
    } else if (!validar_cep(cep_l)) {
        problema = "CEP inválido: informe 8 dígitos."; pagina_erro = 1;
    } else if (strlen(ag_l) != 4) {
        problema = "Agência inválida: informe 4 dígitos."; pagina_erro = 3;
    } else if (strlen(conta_l) < 4 || strlen(conta_l) > 18) {
        problema = "Conta inválida: informe de 4 a 18 dígitos."; pagina_erro = 3;
    } else if (!(strlen(p1) >= 8 && low && up && num && spec)) {
        problema = "A senha precisa ter pelo menos 8 caracteres, letra minúscula, letra maiúscula, número e caractere especial.";
    } else if (strcmp(p1, p2) != 0) {
        problema = "A senha e a confirmação não são iguais. Confira os dois campos e tente novamente.";
    }

    if (problema) {
        if (pagina_erro >= 0 && ong_notebook)
            gtk_notebook_set_current_page(GTK_NOTEBOOK(ong_notebook), pagina_erro);
        mostrar_mensagem(GTK_MESSAGE_ERROR, problema);
        g_free(desc);
        return;
    }

    OngInfo o;
    memset(&o, 0, sizeof(o));
    snprintf(o.razao, sizeof(o.razao), "%s", razao);
    snprintf(o.cnpj, sizeof(o.cnpj), "%s", cnpj_l);
    snprintf(o.categoria, sizeof(o.categoria), "%s", cat);
    snprintf(o.email, sizeof(o.email), "%s", email);
    snprintf(o.telefone, sizeof(o.telefone), "%s", tel_l);
    snprintf(o.cep, sizeof(o.cep), "%s", cep_l);
    snprintf(o.endereco, sizeof(o.endereco), "%s", end);
    snprintf(o.descricao, sizeof(o.descricao), "%s", desc);
    snprintf(o.pix, sizeof(o.pix), "%s", pix);
    snprintf(o.banco, sizeof(o.banco), "%s", banco);
    snprintf(o.agencia, sizeof(o.agencia), "%s", ag_l);
    snprintf(o.conta, sizeof(o.conta), "%s", conta_l);
    g_free(desc);

    /* ONG + fotos são gravadas juntas: se algo falhar, nada fica pela metade */
    DIAG("cad_ong: gravando no banco");
    char erro[200] = "";
    if (!db_iniciar_transacao()) {
        mostrar_mensagem(GTK_MESSAGE_ERROR, db_ultimo_erro());
        return;
    }
    int id = db_inserir_ong(&o, p1, erro, sizeof(erro));
    if (id <= 0) {
        db_desfazer();
        gtk_notebook_set_current_page(GTK_NOTEBOOK(ong_notebook), 0);
        mostrar_mensagem(GTK_MESSAGE_ERROR, erro);
        return;
    }

    GSList *copiadas = NULL;
    int falhou = 0, idx = 1;
    for (GSList *l = ong_lista_fotos; l && !falhou; l = l->next, idx++) {
        char rel[TAM_CAMINHO];
        char *destino = NULL;
        if (copiar_foto_para_app((const char *)l->data, id, idx, rel, sizeof(rel), &destino)) {
            copiadas = g_slist_append(copiadas, destino);
            if (!db_inserir_foto(id, rel)) falhou = 1;
        } else {
            g_free(destino);
            falhou = 1;
        }
    }
    if (falhou || !db_confirmar()) {
        db_desfazer();
        for (GSList *l = copiadas; l; l = l->next) g_remove((const char *)l->data);
        g_slist_free_full(copiadas, g_free);
        mostrar_mensagem(GTK_MESSAGE_ERROR, "Não foi possível salvar as fotos. O cadastro não foi concluído.");
        return;
    }
    g_slist_free_full(copiadas, g_free);

    DIAG("cad_ong: gravado id=%d, fotos copiadas; retornando para login", id);
    limpar_form_ong();
    mostrar_mensagem(GTK_MESSAGE_INFO,
                     "ONG cadastrada com sucesso! Agora entre usando seu e-mail e senha.");
    navegar_para("login_unificado", NULL);
}

static GtkWidget* criar_topico_frame(const char *titulo, GtkWidget *conteudo) {
    GtkWidget *frame = gtk_frame_new(titulo);
    gtk_container_set_border_width(GTK_CONTAINER(frame), 5);
    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_container_set_border_width(GTK_CONTAINER(vbox), 12);
    gtk_box_pack_start(GTK_BOX(vbox), conteudo, TRUE, TRUE, 0);
    gtk_container_add(GTK_CONTAINER(frame), vbox);
    return frame;
}

GtkWidget* build_tela_cad_ong(void) {
    GtkWidget *scrolled = gtk_scrolled_window_new(NULL, NULL);
    
    GtkWidget *vbox_center = gtk_box_new(GTK_ORIENTATION_VERTICAL, 15);
    gtk_container_set_border_width(GTK_CONTAINER(vbox_center), 20);
    gtk_widget_set_valign(vbox_center, GTK_ALIGN_CENTER);
    gtk_widget_set_halign(vbox_center, GTK_ALIGN_CENTER);
    gtk_widget_set_size_request(vbox_center, 620, -1);

    GtkWidget *intro = gtk_label_new("Preencha as cinco abas de informações institucionais. Você pode alternar entre elas sem perder os dados.");
    gtk_label_set_line_wrap(GTK_LABEL(intro), TRUE);
    gtk_box_pack_start(GTK_BOX(vbox_center), intro, FALSE, FALSE, 0);
    ong_notebook = gtk_notebook_new();
    gtk_notebook_set_scrollable(GTK_NOTEBOOK(ong_notebook), TRUE);

    /* Aba 1 — Informações gerais e contato */
    GtkWidget *g1 = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(g1), 8); 
    gtk_grid_set_column_spacing(GTK_GRID(g1), 12);
    
    ong_entry_razao = gtk_entry_new();
    gtk_widget_set_hexpand(ong_entry_razao, TRUE);
    gtk_entry_set_placeholder_text(GTK_ENTRY(ong_entry_razao), "Associação Amigos do Bem");
    
    ong_entry_cnpj = gtk_entry_new();
    gtk_widget_set_hexpand(ong_entry_cnpj, TRUE);
    gtk_entry_set_placeholder_text(GTK_ENTRY(ong_entry_cnpj), "12.345.678/0001-90");
    g_signal_connect(ong_entry_cnpj, "changed", G_CALLBACK(aplicar_mascara_cnpj), NULL);
    
    ong_entry_cat = gtk_entry_new();
    gtk_widget_set_hexpand(ong_entry_cat, TRUE);
    gtk_entry_set_placeholder_text(GTK_ENTRY(ong_entry_cat), "Proteção Animal");

    ong_entry_email = gtk_entry_new();
    gtk_widget_set_hexpand(ong_entry_email, TRUE);
    gtk_entry_set_placeholder_text(GTK_ENTRY(ong_entry_email), "joao@email.com");

    ong_entry_tel = gtk_entry_new();
    gtk_widget_set_hexpand(ong_entry_tel, TRUE);
    gtk_entry_set_placeholder_text(GTK_ENTRY(ong_entry_tel), "(81) 99999-8888");
    g_signal_connect(ong_entry_tel, "changed", G_CALLBACK(aplicar_mascara_telefone), NULL);

    GtkWidget *l_raz = gtk_label_new("Razão Social:"); gtk_label_set_xalign(GTK_LABEL(l_raz), 1.0);
    GtkWidget *l_cnpj = gtk_label_new("CNPJ:"); gtk_label_set_xalign(GTK_LABEL(l_cnpj), 1.0);
    GtkWidget *l_cat = gtk_label_new("Categoria:"); gtk_label_set_xalign(GTK_LABEL(l_cat), 1.0);
    GtkWidget *l_email = gtk_label_new("E-mail:"); gtk_label_set_xalign(GTK_LABEL(l_email), 1.0);
    GtkWidget *l_tel = gtk_label_new("Telefone:"); gtk_label_set_xalign(GTK_LABEL(l_tel), 1.0);

    gtk_grid_attach(GTK_GRID(g1), l_raz, 0, 0, 1, 1); gtk_grid_attach(GTK_GRID(g1), ong_entry_razao, 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(g1), l_cnpj, 0, 1, 1, 1); gtk_grid_attach(GTK_GRID(g1), ong_entry_cnpj, 1, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(g1), l_cat, 0, 2, 1, 1); gtk_grid_attach(GTK_GRID(g1), ong_entry_cat, 1, 2, 1, 1);
    gtk_grid_attach(GTK_GRID(g1), l_email, 0, 3, 1, 1); gtk_grid_attach(GTK_GRID(g1), ong_entry_email, 1, 3, 1, 1);
    gtk_grid_attach(GTK_GRID(g1), l_tel, 0, 4, 1, 1); gtk_grid_attach(GTK_GRID(g1), ong_entry_tel, 1, 4, 1, 1);

    gtk_notebook_append_page(GTK_NOTEBOOK(ong_notebook), criar_topico_frame("Informações gerais", g1), gtk_label_new("Informações gerais"));

    /* 2. Endereço */
    GtkWidget *g2 = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(g2), 8); 
    gtk_grid_set_column_spacing(GTK_GRID(g2), 12);
    
    ong_entry_cep = gtk_entry_new();
    gtk_widget_set_hexpand(ong_entry_cep, TRUE);
    gtk_entry_set_placeholder_text(GTK_ENTRY(ong_entry_cep), "54000-000");
    g_signal_connect(ong_entry_cep, "changed", G_CALLBACK(aplicar_mascara_cep), NULL);
    
    ong_entry_endereco = gtk_entry_new();
    gtk_widget_set_hexpand(ong_entry_endereco, TRUE);
    gtk_entry_set_placeholder_text(GTK_ENTRY(ong_entry_endereco), "Rua das Flores, 123");

    GtkWidget *l_cep = gtk_label_new("CEP:"); gtk_label_set_xalign(GTK_LABEL(l_cep), 1.0);
    GtkWidget *l_end = gtk_label_new("Endereço:"); gtk_label_set_xalign(GTK_LABEL(l_end), 1.0);

    gtk_grid_attach(GTK_GRID(g2), l_cep, 0, 0, 1, 1); gtk_grid_attach(GTK_GRID(g2), ong_entry_cep, 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(g2), l_end, 0, 1, 1, 1); gtk_grid_attach(GTK_GRID(g2), ong_entry_endereco, 1, 1, 1, 1);
    gtk_notebook_append_page(GTK_NOTEBOOK(ong_notebook), criar_topico_frame("Endereço", g2), gtk_label_new("Endereço"));

    /* 3. Detalhes */
    GtkWidget *b3 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
    ong_entry_desc = gtk_text_view_new();
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(ong_entry_desc), GTK_WRAP_WORD_CHAR);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(ong_entry_desc), 8);
    gtk_text_view_set_right_margin(GTK_TEXT_VIEW(ong_entry_desc), 8);
    
    GtkWidget *sc_d = gtk_scrolled_window_new(NULL, NULL); 
    gtk_widget_set_size_request(sc_d, -1, 120);
    gtk_container_add(GTK_CONTAINER(sc_d), ong_entry_desc);
    
    gtk_box_pack_start(GTK_BOX(b3), sc_d, TRUE, TRUE, 0);
    ong_lbl_desc_count = gtk_label_new("0 / 1.500 caracteres");
    gtk_label_set_xalign(GTK_LABEL(ong_lbl_desc_count), 1.0f);
    gtk_widget_set_halign(ong_lbl_desc_count, GTK_ALIGN_END);
    gtk_box_pack_start(GTK_BOX(b3), ong_lbl_desc_count, FALSE, FALSE, 0);
    configurar_contador_texto(ong_entry_desc, ong_lbl_desc_count, 1500);
    gtk_notebook_append_page(GTK_NOTEBOOK(ong_notebook), criar_topico_frame("História, missão e atividades", b3), gtk_label_new("História, missão e atividades"));

    /* 4. Dados Bancários */
    GtkWidget *g4 = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(g4), 8); 
    gtk_grid_set_column_spacing(GTK_GRID(g4), 12);
    
    ong_entry_pix = gtk_entry_new(); 
    gtk_widget_set_hexpand(ong_entry_pix, TRUE);
    gtk_entry_set_placeholder_text(GTK_ENTRY(ong_entry_pix), "Telefone/Email/CNPJ");
    
    ong_entry_banco = gtk_entry_new(); 
    gtk_widget_set_hexpand(ong_entry_banco, TRUE);
    gtk_entry_set_placeholder_text(GTK_ENTRY(ong_entry_banco), "Banco do Brasil");
    
    ong_entry_agencia = gtk_entry_new(); 
    gtk_widget_set_hexpand(ong_entry_agencia, TRUE);
    gtk_entry_set_placeholder_text(GTK_ENTRY(ong_entry_agencia), "1234");
    g_signal_connect(ong_entry_agencia, "changed", G_CALLBACK(aplicar_mascara_agencia), NULL);
    
    ong_entry_conta = gtk_entry_new(); 
    gtk_widget_set_hexpand(ong_entry_conta, TRUE);
    gtk_entry_set_placeholder_text(GTK_ENTRY(ong_entry_conta), "12345678-9");
    g_signal_connect(ong_entry_conta, "changed", G_CALLBACK(aplicar_mascara_conta), NULL);

    GtkWidget *l_pix = gtk_label_new("PIX:"); gtk_label_set_xalign(GTK_LABEL(l_pix), 1.0);
    GtkWidget *l_bco = gtk_label_new("Banco:"); gtk_label_set_xalign(GTK_LABEL(l_bco), 1.0);
    GtkWidget *l_ag = gtk_label_new("Agência:"); gtk_label_set_xalign(GTK_LABEL(l_ag), 1.0);
    GtkWidget *l_cta = gtk_label_new("Conta:"); gtk_label_set_xalign(GTK_LABEL(l_cta), 1.0);

    gtk_grid_attach(GTK_GRID(g4), l_pix, 0, 0, 1, 1); gtk_grid_attach(GTK_GRID(g4), ong_entry_pix, 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(g4), l_bco, 0, 1, 1, 1); gtk_grid_attach(GTK_GRID(g4), ong_entry_banco, 1, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(g4), l_ag, 0, 2, 1, 1); gtk_grid_attach(GTK_GRID(g4), ong_entry_agencia, 1, 2, 1, 1);
    gtk_grid_attach(GTK_GRID(g4), l_cta, 0, 3, 1, 1); gtk_grid_attach(GTK_GRID(g4), ong_entry_conta, 1, 3, 1, 1);
    gtk_notebook_append_page(GTK_NOTEBOOK(ong_notebook), criar_topico_frame("Dados bancários", g4), gtk_label_new("Dados bancários"));

    /* 5. Fotos */
    GtkWidget *b5 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    GtkWidget *lbl_info_fotos = gtk_label_new("Mínimo duas fotos (Recomendado logotipo ser a primeira)");
    gtk_widget_set_halign(lbl_info_fotos, GTK_ALIGN_CENTER);
    
    GtkWidget *btn_f = gtk_button_new_with_label("Escolher Fotos dos Arquivos");
    gtk_widget_set_halign(btn_f, GTK_ALIGN_CENTER);
    g_signal_connect(btn_f, "clicked", G_CALLBACK(on_selecionar_fotos_clicked), NULL);
    
    ong_lbl_fotos_status = gtk_label_new("❌ Nenhuma foto selecionada");
    gtk_widget_set_halign(ong_lbl_fotos_status, GTK_ALIGN_CENTER);

    gtk_box_pack_start(GTK_BOX(b5), lbl_info_fotos, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(b5), btn_f, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(b5), ong_lbl_fotos_status, FALSE, FALSE, 0);
    ong_box_preview_fotos = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 5);
    GtkWidget *sc_preview = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc_preview), GTK_POLICY_AUTOMATIC, GTK_POLICY_NEVER);
    gtk_widget_set_size_request(sc_preview, -1, 130);
    gtk_container_add(GTK_CONTAINER(sc_preview), ong_box_preview_fotos);
    gtk_box_pack_start(GTK_BOX(b5), sc_preview, FALSE, FALSE, 0);
    gtk_notebook_append_page(GTK_NOTEBOOK(ong_notebook), criar_topico_frame("Fotos institucionais", b5), gtk_label_new("Fotos"));
    gtk_box_pack_start(GTK_BOX(vbox_center), ong_notebook, TRUE, TRUE, 0);

    /* Acesso separado das cinco abas institucionais */
    GtkWidget *g6 = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(g6), 8); 
    gtk_grid_set_column_spacing(GTK_GRID(g6), 12);

    ong_entry_pass = gtk_entry_new(); 
    gtk_widget_set_hexpand(ong_entry_pass, TRUE);
    gtk_entry_set_visibility(GTK_ENTRY(ong_entry_pass), FALSE);
    gtk_entry_set_placeholder_text(GTK_ENTRY(ong_entry_pass), "Digite sua senha");

    ong_entry_pass_confirm = gtk_entry_new(); 
    gtk_widget_set_hexpand(ong_entry_pass_confirm, TRUE);
    gtk_entry_set_visibility(GTK_ENTRY(ong_entry_pass_confirm), FALSE);
    gtk_entry_set_placeholder_text(GTK_ENTRY(ong_entry_pass_confirm), "Confirme sua senha");

    GtkWidget *toggle_senha = gtk_check_button_new_with_label("Mostrar");
    GtkWidget *toggle_confirmacao = gtk_check_button_new_with_label("Mostrar");
    g_signal_connect(toggle_senha, "toggled", G_CALLBACK(toggle_password_visibility), ong_entry_pass);
    g_signal_connect(toggle_confirmacao, "toggled", G_CALLBACK(toggle_password_visibility), ong_entry_pass_confirm);
    GtkWidget *linha_senha = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *linha_confirmacao = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(linha_senha), ong_entry_pass, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(linha_senha), toggle_senha, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(linha_confirmacao), ong_entry_pass_confirm, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(linha_confirmacao), toggle_confirmacao, FALSE, FALSE, 0);

    GtkWidget *l_s1 = gtk_label_new("Senha:"); gtk_label_set_xalign(GTK_LABEL(l_s1), 1.0);
    GtkWidget *l_s2 = gtk_label_new("Confirmar Senha:"); gtk_label_set_xalign(GTK_LABEL(l_s2), 1.0);

    GtkWidget *vreq = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_widget_set_halign(vreq, GTK_ALIGN_CENTER);
    ong_req_len = gtk_label_new("❌ Mínimo 8 caracteres");
    ong_req_low = gtk_label_new("❌ Letra minúscula");
    ong_req_up = gtk_label_new("❌ Letra maiúscula");
    ong_req_num = gtk_label_new("❌ Número");
    ong_req_spec = gtk_label_new("❌ Caractere especial");
    
    gtk_box_pack_start(GTK_BOX(vreq), ong_req_len, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vreq), ong_req_low, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vreq), ong_req_up, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vreq), ong_req_num, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vreq), ong_req_spec, FALSE, FALSE, 0);


    gtk_grid_attach(GTK_GRID(g6), l_s1, 0, 0, 1, 1); gtk_grid_attach(GTK_GRID(g6), linha_senha, 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(g6), vreq, 0, 1, 2, 1);
    gtk_grid_attach(GTK_GRID(g6), l_s2, 0, 2, 1, 1); gtk_grid_attach(GTK_GRID(g6), linha_confirmacao, 1, 2, 1, 1);
    
    g_signal_connect(ong_entry_pass, "changed", G_CALLBACK(on_ong_senha_changed), NULL);
    g_signal_connect(ong_entry_pass_confirm, "changed", G_CALLBACK(on_ong_senha_changed), NULL);

    GtkWidget *b6 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_box_pack_start(GTK_BOX(b6), g6, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(vbox_center), criar_topico_frame("Dados de acesso e senha", b6), FALSE, FALSE, 0);

    GtkWidget *btn_c = gtk_button_new_with_label("Concluir Cadastro");
    gtk_widget_set_halign(btn_c, GTK_ALIGN_CENTER);
    g_signal_connect(btn_c, "clicked", G_CALLBACK(on_cadastrar_ong_clicked), NULL);
    gtk_box_pack_start(GTK_BOX(vbox_center), btn_c, FALSE, FALSE, 10);

    gtk_container_add(GTK_CONTAINER(scrolled), vbox_center);
    return criar_cabecalho_com_voltar("selecionar_tipo_cad", scrolled);
}