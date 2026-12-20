#include "home_doador.h"
#include "tela_inicio.h"
#include "utils.h"
#include "db.h"
#include "validacao.h"
#include "seguranca.h"
#include <stdio.h>
#include <string.h>
#include <float.h>

/* Área do doador: explorar ONGs, registrar contribuições,
 * acompanhar o próprio histórico e editar os dados da conta. */

typedef struct {
    int pronto;
    int atualizando_listas;
    int doador_id;
    char nome[160];
    GtkWidget *stack, *lbl_sidebar_nome;
    GtkWidget *lbl_boas_vindas, *lbl_qtd_doacoes, *lbl_total_doado;
    GtkWidget *e_busca, *c_ong_explorar, *box_detalhe, *box_fotos;
    GtkWidget *c_ong_doacao, *c_tipo_doador, *c_forma, *e_valor;
    GtkWidget *box_hist;
    GtkWidget *e_nome, *e_email, *e_senha_atual, *e_senha_nova, *e_senha_conf;
    OngInfo ongs[MAX_ONGS_LISTA];
    int n_ongs;
    OngInfo filtradas[MAX_ONGS_LISTA];
    int n_filtradas;
} HomeDoador;

static HomeDoador D;

static void add_css(GtkWidget *w, const char *classe) {
    if (w && classe) gtk_style_context_add_class(gtk_widget_get_style_context(w), classe);
}

static GtkWidget *card_metrica(const char *titulo, GtkWidget **valor_out) {
    GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_container_set_border_width(GTK_CONTAINER(card), 16);
    add_css(card, "metric-card");
    GtkWidget *t = gtk_label_new(titulo);
    gtk_label_set_xalign(GTK_LABEL(t), 0.0f);
    add_css(t, "metric-caption");
    GtkWidget *v = gtk_label_new("0");
    gtk_label_set_xalign(GTK_LABEL(v), 0.0f);
    add_css(v, "metric-value");
    gtk_box_pack_start(GTK_BOX(card), t, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(card), v, FALSE, FALSE, 0);
    if (valor_out) *valor_out = v;
    return card;
}

static void limpar_box_visual(GtkWidget *box) {
    if (box) gtk_container_foreach(GTK_CONTAINER(box), (GtkCallback)gtk_widget_destroy, NULL);
}

static GtkWidget *campo_visual(const char *rotulo, const char *valor) {
    GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
    gtk_container_set_border_width(GTK_CONTAINER(card), 10);
    add_css(card, "info-card");
    GtkWidget *titulo = gtk_label_new(rotulo ? rotulo : "");
    gtk_label_set_xalign(GTK_LABEL(titulo), 0.0f);
    add_css(titulo, "info-caption");
    GtkWidget *conteudo = gtk_label_new((valor && *valor) ? valor : "Não informado");
    gtk_label_set_xalign(GTK_LABEL(conteudo), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(conteudo), TRUE);
    gtk_label_set_line_wrap_mode(GTK_LABEL(conteudo), PANGO_WRAP_WORD_CHAR);
    gtk_label_set_max_width_chars(GTK_LABEL(conteudo), 58);
    gtk_widget_set_hexpand(conteudo, TRUE);
    gtk_label_set_selectable(GTK_LABEL(conteudo), TRUE);
    add_css(conteudo, "info-value");
    gtk_box_pack_start(GTK_BOX(card), titulo, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(card), conteudo, FALSE, FALSE, 0);
    return card;
}

static GtkWidget *cartao_historico(const DoacaoRegistro *d) {
    GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_container_set_border_width(GTK_CONTAINER(card), 4);
    add_css(card, "transaction-card");
    GtkWidget *topo = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *ong = gtk_label_new(d->entidade[0] ? d->entidade : "Organização beneficiada");
    gtk_label_set_xalign(GTK_LABEL(ong), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(ong), TRUE);
    gtk_widget_set_hexpand(ong, TRUE);
    add_css(ong, "transaction-title");
    char moeda[64]; formatar_moeda(d->valor, moeda, sizeof(moeda));
    GtkWidget *valor = gtk_label_new(moeda);
    gtk_label_set_xalign(GTK_LABEL(valor), 1.0f);
    add_css(valor, "transaction-value");
    gtk_box_pack_start(GTK_BOX(topo), ong, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(topo), valor, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(card), topo, FALSE, FALSE, 0);
    GtkWidget *data = gtk_label_new(d->data[0] ? d->data : "Data indisponível");
    gtk_label_set_xalign(GTK_LABEL(data), 0.0f);
    add_css(data, "page-subtitle");
    gtk_box_pack_start(GTK_BOX(card), data, FALSE, FALSE, 0);
    char detalhe[220];
    snprintf(detalhe, sizeof(detalhe), "Tipo: %s   •   Método: %s",
             d->anonima ? "Doação Anônima" : "Doação Identificada",
             d->pix ? "Pix" : "Cartão de crédito");
    GtkWidget *meta = gtk_label_new(detalhe);
    gtk_label_set_xalign(GTK_LABEL(meta), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(meta), TRUE);
    add_css(meta, "info-value");
    gtk_box_pack_start(GTK_BOX(card), meta, FALSE, FALSE, 0);
    return card;
}

static void limpar_fotos_explorar(void) {
    if (D.box_fotos) gtk_container_foreach(GTK_CONTAINER(D.box_fotos), (GtkCallback)gtk_widget_destroy, NULL);
}

static void iniciar_doacao_ong(GtkButton *button, gpointer data) {
    int ong_id = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "ong-id"));
    for (int i = 0; i < D.n_ongs; i++) {
        if (D.ongs[i].id == ong_id) { gtk_combo_box_set_active(GTK_COMBO_BOX(D.c_ong_doacao), i); break; }
    }
    gtk_stack_set_visible_child_name(GTK_STACK(D.stack), "doar");
}

static void mostrar_detalhe_ong(int idx) {
    if (!D.box_detalhe) return;
    limpar_box_visual(D.box_detalhe);
    D.box_fotos = NULL;
    if (idx < 0 || idx >= D.n_filtradas) {
        const char *msg = D.n_filtradas == 0
            ? "Nenhuma ONG foi encontrada. Tente outro termo de busca ou volte mais tarde."
            : "Selecione uma ONG para visualizar os detalhes.";
        GtkWidget *vazio = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
        gtk_container_set_border_width(GTK_CONTAINER(vazio), 16);
        add_css(vazio, "info-card");
        GtkWidget *label = gtk_label_new(msg);
        gtk_label_set_line_wrap(GTK_LABEL(label), TRUE);
        gtk_label_set_justify(GTK_LABEL(label), GTK_JUSTIFY_CENTER);
        add_css(label, "empty-state");
        gtk_box_pack_start(GTK_BOX(vazio), label, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(D.box_detalhe), vazio, FALSE, TRUE, 0);
        limpar_fotos_explorar();
        gtk_widget_show_all(D.box_detalhe);
        return;
    }
    const OngInfo *o = &D.filtradas[idx];
    char cnpj[32], tel[32], cep[20];
    formatar_cnpj(o->cnpj, cnpj, sizeof(cnpj));
    formatar_telefone(o->telefone, tel, sizeof(tel));
    if (strlen(o->cep) == 8) snprintf(cep, sizeof(cep), "%.5s-%.3s", o->cep, o->cep + 5);
    else snprintf(cep, sizeof(cep), "%s", o->cep);

    GtkWidget *hero = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_container_set_border_width(GTK_CONTAINER(hero), 14);
    add_css(hero, "info-card");
    GtkWidget *nome = gtk_label_new(o->razao);
    gtk_label_set_xalign(GTK_LABEL(nome), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(nome), TRUE);
    add_css(nome, "section-title");
    GtkWidget *categoria = gtk_label_new(o->categoria);
    gtk_label_set_xalign(GTK_LABEL(categoria), 0.0f);
    add_css(categoria, "page-subtitle");
    gtk_box_pack_start(GTK_BOX(hero), nome, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(hero), categoria, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(D.box_detalhe), hero, FALSE, TRUE, 0);
    D.box_fotos = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_set_halign(D.box_fotos, GTK_ALIGN_START);
    exibir_fotos_ong(D.box_fotos, o->id, 230);
    gtk_box_pack_start(GTK_BOX(D.box_detalhe), D.box_fotos, FALSE, FALSE, 0);
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
    gtk_grid_set_row_spacing(GTK_GRID(grid), 10);
    gtk_grid_attach(GTK_GRID(grid), campo_visual("CNPJ", cnpj), 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), campo_visual("E-mail de contato", o->email), 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), campo_visual("Telefone", tel), 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), campo_visual("CEP", cep), 1, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), campo_visual("Endereço", o->endereco), 0, 2, 2, 1);
    gtk_grid_attach(GTK_GRID(grid), campo_visual("História, missão e atividades", o->descricao), 0, 3, 2, 1);
    gtk_box_pack_start(GTK_BOX(D.box_detalhe), grid, FALSE, TRUE, 0);

    GtkWidget *nota = gtk_label_new("Informações públicas fornecidas pela organização. Dados bancários completos não são exibidos nesta área.");
    gtk_label_set_xalign(GTK_LABEL(nota), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(nota), TRUE);
    add_css(nota, "page-subtitle");
    gtk_box_pack_start(GTK_BOX(D.box_detalhe), nota, FALSE, TRUE, 0);

    GtkWidget *btn_doar = gtk_button_new_with_label("Realizar Doação");
    add_css(btn_doar, "primary-button");
    g_object_set_data(G_OBJECT(btn_doar), "ong-id", GINT_TO_POINTER(o->id));
    g_signal_connect(btn_doar, "clicked", G_CALLBACK(iniciar_doacao_ong), NULL);
    gtk_widget_set_halign(btn_doar, GTK_ALIGN_START);
    gtk_widget_set_margin_top(btn_doar, 6);
    gtk_widget_set_margin_bottom(btn_doar, 8);
    gtk_box_pack_start(GTK_BOX(D.box_detalhe), btn_doar, FALSE, FALSE, 0);
    gtk_widget_show_all(D.box_detalhe);
}

static void preencher_exploracao(void) {
    if (!D.pronto || D.atualizando_listas) return;
    const char *filtro = D.e_busca ? gtk_entry_get_text(GTK_ENTRY(D.e_busca)) : "";
    D.n_filtradas = db_listar_ongs(filtro, D.filtradas, MAX_ONGS_LISTA);
    D.atualizando_listas = 1;
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(D.c_ong_explorar));
    for (int i=0; i<D.n_filtradas; i++)
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(D.c_ong_explorar), D.filtradas[i].razao);
    if (D.n_filtradas > 0) gtk_combo_box_set_active(GTK_COMBO_BOX(D.c_ong_explorar), 0);
    else gtk_combo_box_set_active(GTK_COMBO_BOX(D.c_ong_explorar), -1);
    D.atualizando_listas = 0;
    mostrar_detalhe_ong(D.n_filtradas ? 0 : -1);
}

static void carregar_ongs_para_doacao(void) {
    D.n_ongs = db_listar_ongs("", D.ongs, MAX_ONGS_LISTA);
    D.atualizando_listas = 1;
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(D.c_ong_doacao));
    for (int i=0; i<D.n_ongs; i++)
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(D.c_ong_doacao), D.ongs[i].razao);
    if (D.n_ongs > 0) gtk_combo_box_set_active(GTK_COMBO_BOX(D.c_ong_doacao), 0);
    else gtk_combo_box_set_active(GTK_COMBO_BOX(D.c_ong_doacao), -1);
    D.atualizando_listas = 0;
}

static void atualizar_historico(void) {
    if (!D.box_hist) return;
    limpar_box_visual(D.box_hist);
    DoacaoRegistro registros[500];
    int n = db_listar_doacoes_doador(D.doador_id, registros, 500);
    if (n <= 0) {
        GtkWidget *vazio = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
        gtk_container_set_border_width(GTK_CONTAINER(vazio), 18);
        add_css(vazio, "info-card");
        GtkWidget *label = gtk_label_new("Você ainda não registrou doações. Explore as ONGs para conhecer as causas disponíveis e, quando quiser, registre sua contribuição.");
        gtk_label_set_line_wrap(GTK_LABEL(label), TRUE);
        gtk_label_set_justify(GTK_LABEL(label), GTK_JUSTIFY_CENTER);
        add_css(label, "empty-state");
        gtk_box_pack_start(GTK_BOX(vazio), label, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(D.box_hist), vazio, FALSE, TRUE, 0);
    } else {
        int qtd_resumo = 0; double total = 0; char moeda[64], qtd[160];
        db_resumo_doador(D.doador_id, &qtd_resumo, &total);
        formatar_moeda(total, moeda, sizeof(moeda));
        snprintf(qtd, sizeof(qtd), "%d %s %s · total %s", qtd_resumo, qtd_resumo == 1 ? "contribuição" : "contribuições", qtd_resumo == 1 ? "registrada" : "registradas", moeda);
        GtkWidget *resumo = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
        gtk_container_set_border_width(GTK_CONTAINER(resumo), 14);
        add_css(resumo, "info-card");
        GtkWidget *t = gtk_label_new("Resumo das contribuições");
        gtk_label_set_xalign(GTK_LABEL(t), 0.0f); add_css(t, "info-caption");
        GtkWidget *v = gtk_label_new(qtd);
        gtk_label_set_xalign(GTK_LABEL(v), 0.0f); add_css(v, "metric-value");
        gtk_box_pack_start(GTK_BOX(resumo), t, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(resumo), v, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(D.box_hist), resumo, FALSE, TRUE, 0);
        for (int i = 0; i < n; i++)
            gtk_box_pack_start(GTK_BOX(D.box_hist), cartao_historico(&registros[i]), FALSE, TRUE, 5);
    }
    gtk_widget_show_all(D.box_hist);
}

static void atualizar_painel(void) {
    if (!D.pronto) return;
    int qtd=0; double total=0; char moeda[64], n[48];
    db_resumo_doador(D.doador_id,&qtd,&total);
    formatar_moeda(total,moeda,sizeof(moeda));
    snprintf(n,sizeof(n),"%d",qtd);
    gtk_label_set_text(GTK_LABEL(D.lbl_boas_vindas),D.nome);
    gtk_label_set_text(GTK_LABEL(D.lbl_qtd_doacoes),n);
    gtk_label_set_text(GTK_LABEL(D.lbl_total_doado),moeda);
}

static void preencher_perfil(void) {
    DoadorInfo d;
    if (!D.e_nome || !db_buscar_doador(D.doador_id,&d)) return;
    gtk_entry_set_text(GTK_ENTRY(D.e_nome),d.nome);
    gtk_entry_set_text(GTK_ENTRY(D.e_email),d.email);
    gtk_entry_set_text(GTK_ENTRY(D.e_senha_atual),"");
    gtk_entry_set_text(GTK_ENTRY(D.e_senha_nova),"");
    gtk_entry_set_text(GTK_ENTRY(D.e_senha_conf),"");
}

static void atualizar_pagina_atual(void) {
    if (!D.pronto) return;
    const char *p = gtk_stack_get_visible_child_name(GTK_STACK(D.stack));
    if (!p) return;
    if (strcmp(p,"painel")==0) atualizar_painel();
    else if (strcmp(p,"explorar")==0) preencher_exploracao();
    else if (strcmp(p,"historico")==0) atualizar_historico();
    else if (strcmp(p,"perfil")==0) preencher_perfil();
    else if (strcmp(p,"doar")==0) carregar_ongs_para_doacao();
}

static void on_page_changed(GObject *obj, GParamSpec *pspec, gpointer data) {
    atualizar_pagina_atual();
}
static void on_home_destroyed(GtkWidget *w, gpointer data) { D.pronto=0; }
static void on_logout(GtkButton *button, gpointer data) {
    db_encerrar_sessao();
    navegar_para("tela_inicio",NULL);
}
static void abrir_explorar(GtkButton *b, gpointer data) { gtk_stack_set_visible_child_name(GTK_STACK(D.stack),"explorar"); }
static void abrir_historico(GtkButton *b, gpointer data) { gtk_stack_set_visible_child_name(GTK_STACK(D.stack),"historico"); }

static GtkWidget *pagina_painel(void) {
    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL,18);
    gtk_container_set_border_width(GTK_CONTAINER(root),18);
    GtkWidget *eyebrow = gtk_label_new("SUA ÁREA DE CONTRIBUIÇÃO");
    gtk_label_set_xalign(GTK_LABEL(eyebrow),0.0f); add_css(eyebrow,"page-subtitle");
    D.lbl_boas_vindas = gtk_label_new(D.nome);
    gtk_label_set_xalign(GTK_LABEL(D.lbl_boas_vindas),0.0f); add_css(D.lbl_boas_vindas,"page-title");
    gtk_box_pack_start(GTK_BOX(root),eyebrow,FALSE,FALSE,0);
    gtk_box_pack_start(GTK_BOX(root),D.lbl_boas_vindas,FALSE,FALSE,0);
    GtkWidget *grid=gtk_grid_new(); gtk_grid_set_column_spacing(GTK_GRID(grid),14); gtk_grid_set_row_spacing(GTK_GRID(grid),14);
    GtkWidget *m1=card_metrica("DOAÇÕES REGISTRADAS",&D.lbl_qtd_doacoes);
    GtkWidget *m2=card_metrica("TOTAL DOADO (REGISTRADO)",&D.lbl_total_doado);
    gtk_widget_set_size_request(m1,190,90); gtk_widget_set_size_request(m2,230,90);
    gtk_grid_attach(GTK_GRID(grid),m1,0,0,1,1);
    gtk_grid_attach(GTK_GRID(grid),m2,1,0,1,1);
    gtk_box_pack_start(GTK_BOX(root),grid,FALSE,FALSE,0);
    GtkWidget *texto=gtk_label_new("Conheça as organizações cadastradas, explore suas histórias e escolha uma causa para apoiar.");
    gtk_label_set_line_wrap(GTK_LABEL(texto),TRUE); gtk_label_set_xalign(GTK_LABEL(texto),0.0f); add_css(texto,"page-subtitle");
    gtk_box_pack_start(GTK_BOX(root),texto,FALSE,FALSE,0);
    GtkWidget *atalhos=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,10);
    GtkWidget *b1=gtk_button_new_with_label("Explorar ONGs");
    GtkWidget *b3=gtk_button_new_with_label("Meu histórico");
    g_signal_connect(b1,"clicked",G_CALLBACK(abrir_explorar),NULL);
    g_signal_connect(b3,"clicked",G_CALLBACK(abrir_historico),NULL);
    gtk_box_pack_start(GTK_BOX(atalhos),b1,FALSE,FALSE,0);
    gtk_box_pack_start(GTK_BOX(atalhos),b3,FALSE,FALSE,0);
    gtk_box_pack_start(GTK_BOX(root),atalhos,FALSE,FALSE,0);
    return criar_pagina("Painel inicial",root);
}

static void on_ong_explorar_selecionada(GtkComboBox *combo, gpointer data) {
    if (!D.pronto || D.atualizando_listas) return;
    mostrar_detalhe_ong(gtk_combo_box_get_active(combo));
}
static void on_buscar_ongs(GtkButton *b, gpointer data) { preencher_exploracao(); }

static GtkWidget *pagina_explorar(void) {
    GtkWidget *root=gtk_box_new(GTK_ORIENTATION_VERTICAL,10);
    GtkWidget *busca=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,8);
    D.e_busca=gtk_entry_new(); gtk_widget_set_hexpand(D.e_busca,TRUE);
    gtk_entry_set_placeholder_text(GTK_ENTRY(D.e_busca),"Buscar ONG por nome ou categoria");
    GtkWidget *btn=gtk_button_new_with_label("Buscar");
    g_signal_connect(btn,"clicked",G_CALLBACK(on_buscar_ongs),NULL);
    g_signal_connect(D.e_busca,"activate",G_CALLBACK(on_buscar_ongs),NULL);
    gtk_box_pack_start(GTK_BOX(busca),D.e_busca,TRUE,TRUE,0);
    gtk_box_pack_start(GTK_BOX(busca),btn,FALSE,FALSE,0);
    gtk_box_pack_start(GTK_BOX(root),busca,FALSE,FALSE,0);
    D.c_ong_explorar=gtk_combo_box_text_new();
    gtk_box_pack_start(GTK_BOX(root),D.c_ong_explorar,FALSE,FALSE,0);
    g_signal_connect(D.c_ong_explorar,"changed",G_CALLBACK(on_ong_explorar_selecionada),NULL);
    D.box_detalhe=gtk_box_new(GTK_ORIENTATION_VERTICAL,10);
    gtk_box_pack_start(GTK_BOX(root),D.box_detalhe,FALSE,TRUE,0);
    return criar_pagina("Explorar ONGs",root);
}

static void on_realizar_doacao(GtkButton *button, gpointer data) {
    int idx=gtk_combo_box_get_active(GTK_COMBO_BOX(D.c_ong_doacao));
    if (D.doador_id<=0) { mostrar_mensagem(GTK_MESSAGE_ERROR,"Sua sessão não é válida. Entre novamente."); return; }
    if (idx<0 || idx>=D.n_ongs) { mostrar_mensagem(GTK_MESSAGE_WARNING,"Não há ONGs cadastradas para receber doações."); return; }
    int tipo_idx=gtk_combo_box_get_active(GTK_COMBO_BOX(D.c_tipo_doador));
    int forma_idx=gtk_combo_box_get_active(GTK_COMBO_BOX(D.c_forma));
    if (tipo_idx<0 || forma_idx<0) { mostrar_mensagem(GTK_MESSAGE_ERROR,"Selecione o tipo de doador e o método de pagamento."); return; }
    double valor=0;
    char erro[300]="";
    if (!ler_decimal(gtk_entry_get_text(GTK_ENTRY(D.e_valor)),0.0,DBL_MAX,&valor) || !validar_valor_doacao(valor,erro,sizeof(erro))) {
        mostrar_mensagem(GTK_MESSAGE_ERROR,erro[0] ? erro : "Informe um valor numérico maior que zero, por exemplo 50,00.");
        return;
    }
    DoadorInfo perfil_doador;
    const char *tipo_identificado = "Pessoa Física";
    if (db_buscar_doador(D.doador_id, &perfil_doador) && strstr(perfil_doador.tipo, "Jurídica"))
        tipo_identificado = "Pessoa Jurídica";
    const char *tipo = (tipo_idx == 1) ? "Anônimo" : tipo_identificado;
    const OngInfo *o=&D.ongs[idx];
    char moeda[64], pergunta[500];
    formatar_moeda(valor,moeda,sizeof(moeda));
    snprintf(pergunta,sizeof(pergunta),"Confirmar a doação de %s para %s como %s?",moeda,o->razao,tipo_idx == 1 ? "Doação Anônima" : "Doação Identificada");
    if (!confirmar_acao(pergunta)) return;
    int id=db_inserir_doacao_detalhada(o->id,D.doador_id,valor,forma_idx==0,tipo,erro,sizeof(erro));
    if (id<=0) { mostrar_mensagem(GTK_MESSAGE_ERROR,erro[0] ? erro : "Não foi possível registrar a doação."); return; }
    char mensagem[700];
    if (forma_idx==0) {
        snprintf(mensagem,sizeof(mensagem),"Sua doação foi registrada com sucesso!\n\nChave Pix da organização: %s",o->pix);
    } else {
        snprintf(mensagem,sizeof(mensagem),"Sua doação foi registrada com sucesso!");
    }
    gtk_entry_set_text(GTK_ENTRY(D.e_valor),"");
    mostrar_mensagem(GTK_MESSAGE_INFO,mensagem);
    atualizar_painel();
    atualizar_historico();
}

static void voltar_explorar_doacao(GtkButton *button, gpointer data) {
    gtk_stack_set_visible_child_name(GTK_STACK(D.stack), "explorar");
}

static GtkWidget *pagina_doacao(void) {
    GtkWidget *root=gtk_box_new(GTK_ORIENTATION_VERTICAL,14);
    GtkWidget *voltar = gtk_button_new_with_label("← Voltar para Explorar ONGs");
    gtk_widget_set_halign(voltar, GTK_ALIGN_START);
    g_signal_connect(voltar, "clicked", G_CALLBACK(voltar_explorar_doacao), NULL);
    gtk_box_pack_start(GTK_BOX(root), voltar, FALSE, FALSE, 0);
    GtkWidget *nota=gtk_label_new("Informe os detalhes da sua contribuição para a organização escolhida.");
    gtk_label_set_line_wrap(GTK_LABEL(nota),TRUE); gtk_label_set_xalign(GTK_LABEL(nota),0.0f);
    gtk_box_pack_start(GTK_BOX(root),nota,FALSE,FALSE,0);
    GtkWidget *grid=gtk_grid_new(); gtk_grid_set_row_spacing(GTK_GRID(grid),12); gtk_grid_set_column_spacing(GTK_GRID(grid),12);
    GtkWidget *l1=gtk_label_new("ONG destinatária:"); gtk_label_set_xalign(GTK_LABEL(l1),0.0f);
    D.c_ong_doacao=gtk_combo_box_text_new(); gtk_widget_set_hexpand(D.c_ong_doacao,TRUE);
    GtkWidget *l2=gtk_label_new("Identificação:"); gtk_label_set_xalign(GTK_LABEL(l2),0.0f);
    D.c_tipo_doador=gtk_combo_box_text_new();
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(D.c_tipo_doador),"Doação Identificada");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(D.c_tipo_doador),"Doação Anônima");
    gtk_combo_box_set_active(GTK_COMBO_BOX(D.c_tipo_doador),0);
    GtkWidget *l3=gtk_label_new("Método de pagamento:"); gtk_label_set_xalign(GTK_LABEL(l3),0.0f);
    D.c_forma=gtk_combo_box_text_new();
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(D.c_forma),"Pix");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(D.c_forma),"Cartão de crédito");
    gtk_combo_box_set_active(GTK_COMBO_BOX(D.c_forma),0);
    GtkWidget *l4=gtk_label_new("Valor em reais:"); gtk_label_set_xalign(GTK_LABEL(l4),0.0f);
    D.e_valor=gtk_entry_new(); gtk_entry_set_placeholder_text(GTK_ENTRY(D.e_valor),"Ex.: 50,00");
    gtk_grid_attach(GTK_GRID(grid),l1,0,0,1,1); gtk_grid_attach(GTK_GRID(grid),D.c_ong_doacao,1,0,1,1);
    gtk_grid_attach(GTK_GRID(grid),l2,0,1,1,1); gtk_grid_attach(GTK_GRID(grid),D.c_tipo_doador,1,1,1,1);
    gtk_grid_attach(GTK_GRID(grid),l3,0,2,1,1); gtk_grid_attach(GTK_GRID(grid),D.c_forma,1,2,1,1);
    gtk_grid_attach(GTK_GRID(grid),l4,0,3,1,1); gtk_grid_attach(GTK_GRID(grid),D.e_valor,1,3,1,1);
    gtk_box_pack_start(GTK_BOX(root),grid,FALSE,FALSE,0);
    GtkWidget *btn=gtk_button_new_with_label("Confirmar registro da doação"); add_css(btn,"primary-button");
    gtk_widget_set_halign(btn,GTK_ALIGN_START); g_signal_connect(btn,"clicked",G_CALLBACK(on_realizar_doacao),NULL);
    gtk_box_pack_start(GTK_BOX(root),btn,FALSE,FALSE,0);
    return criar_pagina("Realizar doação",root);
}

static GtkWidget *pagina_historico(void) {
    GtkWidget *root=gtk_box_new(GTK_ORIENTATION_VERTICAL,10);
    GtkWidget *nota=gtk_label_new("Este histórico é privado da sua conta e inclui contribuições anônimas registradas por você.");
    gtk_label_set_line_wrap(GTK_LABEL(nota),TRUE); gtk_label_set_xalign(GTK_LABEL(nota),0.0f);
    gtk_box_pack_start(GTK_BOX(root),nota,FALSE,FALSE,0);
    D.box_hist=gtk_box_new(GTK_ORIENTATION_VERTICAL,10);
    gtk_box_pack_start(GTK_BOX(root),D.box_hist,FALSE,TRUE,0);
    return criar_pagina("Meu histórico de doações",root);
}

static GtkWidget *entry_labeled(GtkGrid *grid,const char *label,GtkWidget **entry,int row) {
    GtkWidget *l=gtk_label_new(label); gtk_label_set_xalign(GTK_LABEL(l),0.0f);
    *entry=gtk_entry_new(); gtk_widget_set_hexpand(*entry,TRUE);
    gtk_grid_attach(grid,l,0,row,1,1); gtk_grid_attach(grid,*entry,1,row,1,1);
    return *entry;
}

static void salvar_perfil_doador(GtkButton *button,gpointer data) {
    const char *nome=gtk_entry_get_text(GTK_ENTRY(D.e_nome));
    const char *email=gtk_entry_get_text(GTK_ENTRY(D.e_email));
    const char *atual=gtk_entry_get_text(GTK_ENTRY(D.e_senha_atual));
    const char *nova=gtk_entry_get_text(GTK_ENTRY(D.e_senha_nova));
    const char *conf=gtk_entry_get_text(GTK_ENTRY(D.e_senha_conf));
    int altera=(*atual || *nova || *conf);
    if (strlen(nome)<3 || strlen(nome)>120) { mostrar_mensagem(GTK_MESSAGE_ERROR,"Informe seu nome completo (3 a 120 caracteres)."); return; }
    if (!validar_email_estrito(email)) { mostrar_mensagem(GTK_MESSAGE_ERROR,"Informe um e-mail válido."); return; }
    if (altera) {
        int low=0,up=0,num=0,spec=0; validar_regras_senha(nova,&low,&up,&num,&spec);
        if (!*atual || !(strlen(nova)>=8 && low && up && num && spec) || strcmp(nova,conf)!=0) {
            mostrar_mensagem(GTK_MESSAGE_ERROR,"Para alterar a senha, informe a senha atual e uma nova senha com 8+ caracteres, minúscula, maiúscula, número, símbolo e confirmação idêntica."); return;
        }
    }
    char erro[300]="";
    if (!db_iniciar_transacao()) {
        mostrar_mensagem(GTK_MESSAGE_ERROR, db_ultimo_erro());
        return;
    }
    int ok=db_atualizar_doador_perfil(D.doador_id,nome,email,erro,sizeof(erro));
    if (ok && altera) ok=db_alterar_senha(0,D.doador_id,atual,nova,erro,sizeof(erro));
    if (!ok || !db_confirmar()) {
        db_desfazer();
        mostrar_mensagem(GTK_MESSAGE_ERROR,erro[0] ? erro : "Não foi possível atualizar o perfil.");
        return;
    }
    snprintf(D.nome,sizeof(D.nome),"%s",nome);
    if (D.lbl_sidebar_nome) gtk_label_set_text(GTK_LABEL(D.lbl_sidebar_nome), D.nome);
    gtk_entry_set_text(GTK_ENTRY(D.e_senha_atual),"");
    gtk_entry_set_text(GTK_ENTRY(D.e_senha_nova),"");
    gtk_entry_set_text(GTK_ENTRY(D.e_senha_conf),"");
    atualizar_painel();
    mostrar_mensagem(GTK_MESSAGE_INFO,"Seu perfil foi atualizado com sucesso.");
}

static GtkWidget *pagina_perfil(void) {
    GtkWidget *root=gtk_box_new(GTK_ORIENTATION_VERTICAL,14);
    GtkWidget *nota=gtk_label_new("Edite seu nome e e-mail de acesso. Os campos obrigatórios do cadastro original (documento e telefone) continuam associados à conta.");
    gtk_label_set_line_wrap(GTK_LABEL(nota),TRUE); gtk_label_set_xalign(GTK_LABEL(nota),0.0f);
    gtk_box_pack_start(GTK_BOX(root),nota,FALSE,FALSE,0);
    GtkWidget *grid=gtk_grid_new(); gtk_grid_set_row_spacing(GTK_GRID(grid),10); gtk_grid_set_column_spacing(GTK_GRID(grid),12);
    entry_labeled(GTK_GRID(grid),"Nome completo:",&D.e_nome,0);
    entry_labeled(GTK_GRID(grid),"E-mail:",&D.e_email,1);
    gtk_box_pack_start(GTK_BOX(root),grid,FALSE,FALSE,0);
    GtkWidget *section=gtk_label_new("Alteração de senha (opcional)"); gtk_label_set_xalign(GTK_LABEL(section),0.0f); add_css(section,"section-title");
    gtk_box_pack_start(GTK_BOX(root),section,FALSE,FALSE,0);
    GtkWidget *gp=gtk_grid_new(); gtk_grid_set_row_spacing(GTK_GRID(gp),10); gtk_grid_set_column_spacing(GTK_GRID(gp),12);
    entry_labeled(GTK_GRID(gp),"Senha atual:",&D.e_senha_atual,0);
    entry_labeled(GTK_GRID(gp),"Nova senha:",&D.e_senha_nova,1);
    entry_labeled(GTK_GRID(gp),"Confirmar nova senha:",&D.e_senha_conf,2);
    gtk_entry_set_visibility(GTK_ENTRY(D.e_senha_atual),FALSE); gtk_entry_set_visibility(GTK_ENTRY(D.e_senha_nova),FALSE); gtk_entry_set_visibility(GTK_ENTRY(D.e_senha_conf),FALSE);
    gtk_box_pack_start(GTK_BOX(root),gp,FALSE,FALSE,0);
    GtkWidget *btn=gtk_button_new_with_label("Salvar perfil"); add_css(btn,"primary-button"); gtk_widget_set_halign(btn,GTK_ALIGN_START);
    g_signal_connect(btn,"clicked",G_CALLBACK(salvar_perfil_doador),NULL);
    gtk_box_pack_start(GTK_BOX(root),btn,FALSE,FALSE,0);
    return criar_pagina("Meu perfil",root);
}

GtkWidget *build_tela_home_doador(int doador_id,const char *nome_doador) {
    D.pronto=0;
    D.doador_id=doador_id;
    snprintf(D.nome,sizeof(D.nome),"%s",(nome_doador && *nome_doador) ? nome_doador : "Doador");
    GtkWidget *root=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,0);
    D.stack=gtk_stack_new(); gtk_stack_set_transition_type(GTK_STACK(D.stack),GTK_STACK_TRANSITION_TYPE_CROSSFADE);
    gtk_widget_set_hexpand(D.stack,TRUE);
    gtk_stack_add_titled(GTK_STACK(D.stack),pagina_painel(),"painel","Painel inicial");
    gtk_stack_add_titled(GTK_STACK(D.stack),pagina_explorar(),"explorar","Explorar ONGs");
    gtk_stack_add_named(GTK_STACK(D.stack),pagina_doacao(),"doar");
    gtk_stack_add_titled(GTK_STACK(D.stack),pagina_historico(),"historico","Meu histórico de doações");
    gtk_stack_add_titled(GTK_STACK(D.stack),pagina_perfil(),"perfil","Meu perfil");

    GtkWidget *left=gtk_box_new(GTK_ORIENTATION_VERTICAL,10); gtk_widget_set_size_request(left,245,-1); add_css(left,"sidebar");
    D.lbl_sidebar_nome=gtk_label_new(D.nome); gtk_label_set_line_wrap(GTK_LABEL(D.lbl_sidebar_nome),TRUE); gtk_label_set_xalign(GTK_LABEL(D.lbl_sidebar_nome),0.0f); add_css(D.lbl_sidebar_nome,"sidebar-title");
    GtkWidget *sub=gtk_label_new("Área do doador"); gtk_label_set_xalign(GTK_LABEL(sub),0.0f); add_css(sub,"sidebar-subtitle");
    GtkWidget *sidebar=gtk_stack_sidebar_new(); gtk_stack_sidebar_set_stack(GTK_STACK_SIDEBAR(sidebar),GTK_STACK(D.stack)); gtk_widget_set_vexpand(sidebar,TRUE);
    GtkWidget *sair=gtk_button_new_with_label("Sair da conta"); add_css(sair,"logout-button"); g_signal_connect(sair,"clicked",G_CALLBACK(on_logout),NULL);
    GtkWidget *marca = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(marca), criar_logo_hopebridge(38), FALSE, FALSE, 0);
    GtkWidget *nome_marca = gtk_label_new("HopeBridge");
    gtk_label_set_xalign(GTK_LABEL(nome_marca), 0.0f); add_css(nome_marca, "brand-title");
    gtk_box_pack_start(GTK_BOX(marca), nome_marca, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(left), marca, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(left),D.lbl_sidebar_nome,FALSE,FALSE,0); gtk_box_pack_start(GTK_BOX(left),sub,FALSE,FALSE,0);
    gtk_box_pack_start(GTK_BOX(left),sidebar,TRUE,TRUE,0); gtk_box_pack_start(GTK_BOX(left),sair,FALSE,FALSE,0);
    gtk_box_pack_start(GTK_BOX(root),left,FALSE,FALSE,0);
    gtk_box_pack_start(GTK_BOX(root),gtk_separator_new(GTK_ORIENTATION_VERTICAL),FALSE,FALSE,0);
    gtk_box_pack_start(GTK_BOX(root),D.stack,TRUE,TRUE,0);
    g_signal_connect(root,"destroy",G_CALLBACK(on_home_destroyed),NULL);
    g_signal_connect(D.stack,"notify::visible-child-name",G_CALLBACK(on_page_changed),NULL);
    D.pronto=1;
    gtk_stack_set_visible_child_name(GTK_STACK(D.stack),"painel");
    atualizar_painel();
    carregar_ongs_para_doacao();
    preencher_exploracao();
    atualizar_historico();
    return root;
}
