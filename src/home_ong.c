#include "home_ong.h"
#include "tela_inicio.h"
#include "utils.h"
#include "db.h"
#include "validacao.h"
#include "seguranca.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <glib/gstdio.h>

extern GtkWidget *window;

/* Painel institucional dedicado às informações e contribuições da ONG. */

typedef struct {
    int pronto;
    int ong_id;
    char nome[160];
    GtkWidget *stack, *lbl_sidebar_nome;
    GtkWidget *lbl_painel_nome, *lbl_painel_categoria, *lbl_qtd_doacoes, *lbl_total;
    GtkWidget *box_perfil, *box_fotos, *box_doacoes, *box_indicadores;
    GtkWidget *e_razao, *e_cnpj, *e_categoria, *e_email, *e_tel, *e_cep, *e_endereco;
    GtkWidget *tv_descricao, *e_pix, *e_banco, *e_agencia, *e_conta;
    GtkWidget *e_senha_atual, *e_senha_nova, *e_senha_conf, *lbl_fotos_status, *lbl_desc_count;
    GSList *fotos_substitutas;
} HomeOng;

static HomeOng H;
static void abrir_doacoes(GtkButton *b, gpointer data);
static void abrir_indicadores(GtkButton *b, gpointer data);
static void abrir_editar(GtkButton *b, gpointer data);

static void free_fotos_substitutas(void) {
    if (H.fotos_substitutas) {
        g_slist_free_full(H.fotos_substitutas, g_free);
        H.fotos_substitutas = NULL;
    }
}

static void add_css(GtkWidget *w, const char *classe) {
    if (w && classe) gtk_style_context_add_class(gtk_widget_get_style_context(w), classe);
}

static GtkWidget *titulo_separador(const char *titulo) {
    GtkWidget *lbl = gtk_label_new(titulo);
    gtk_label_set_xalign(GTK_LABEL(lbl), 0.0f);
    add_css(lbl, "section-title");
    gtk_widget_set_margin_top(lbl, 8);
    gtk_widget_set_margin_bottom(lbl, 4);
    return lbl;
}

static GtkWidget *card_metrica(const char *titulo, GtkWidget **valor_out) {
    GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_container_set_border_width(GTK_CONTAINER(card), 16);
    add_css(card, "metric-card");
    GtkWidget *t = gtk_label_new(titulo);
    gtk_label_set_xalign(GTK_LABEL(t), 0.0f);
    add_css(t, "metric-caption");
    GtkWidget *v = gtk_label_new("—");
    gtk_label_set_xalign(GTK_LABEL(v), 0.0f);
    add_css(v, "metric-value");
    gtk_box_pack_start(GTK_BOX(card), t, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(card), v, FALSE, FALSE, 0);
    if (valor_out) *valor_out = v;
    return card;
}

static void limpar_box(GtkWidget *box) {
    if (box) gtk_container_foreach(GTK_CONTAINER(box), (GtkCallback)gtk_widget_destroy, NULL);
}

static GtkWidget *campo_info(const char *rotulo, const char *valor) {
    GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
    gtk_container_set_border_width(GTK_CONTAINER(card), 10);
    add_css(card, "info-card");
    GtkWidget *caption = gtk_label_new(rotulo ? rotulo : "");
    gtk_label_set_xalign(GTK_LABEL(caption), 0.0f);
    add_css(caption, "info-caption");
    GtkWidget *value = gtk_label_new((valor && *valor) ? valor : "Não informado");
    gtk_label_set_xalign(GTK_LABEL(value), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(value), TRUE);
    gtk_label_set_line_wrap_mode(GTK_LABEL(value), PANGO_WRAP_WORD_CHAR);
    gtk_label_set_max_width_chars(GTK_LABEL(value), 58);
    gtk_widget_set_hexpand(value, TRUE);
    gtk_label_set_selectable(GTK_LABEL(value), TRUE);
    add_css(value, "info-value");
    gtk_box_pack_start(GTK_BOX(card), caption, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(card), value, FALSE, FALSE, 0);
    return card;
}

static void adicionar_campo_grid(GtkGrid *grid, int coluna, int linha, int largura,
                                 const char *rotulo, const char *valor) {
    GtkWidget *card = campo_info(rotulo, valor);
    gtk_widget_set_hexpand(card, TRUE);
    gtk_grid_attach(grid, card, coluna, linha, largura, 1);
}

static GtkWidget *estado_vazio(const char *mensagem) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_container_set_border_width(GTK_CONTAINER(box), 18);
    add_css(box, "info-card");
    GtkWidget *label = gtk_label_new(mensagem);
    gtk_label_set_line_wrap(GTK_LABEL(label), TRUE);
    gtk_label_set_justify(GTK_LABEL(label), GTK_JUSTIFY_CENTER);
    gtk_label_set_xalign(GTK_LABEL(label), 0.5f);
    add_css(label, "empty-state");
    gtk_box_pack_start(GTK_BOX(box), label, FALSE, FALSE, 0);
    return box;
}

static GtkWidget *cartao_doacao(const DoacaoRegistro *d, int perfil_ong) {
    GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_container_set_border_width(GTK_CONTAINER(card), 4);
    add_css(card, "transaction-card");

    GtkWidget *topo = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *entidade = gtk_label_new(d->entidade[0] ? d->entidade : (perfil_ong ? "Doador" : "ONG"));
    gtk_label_set_xalign(GTK_LABEL(entidade), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(entidade), TRUE);
    gtk_widget_set_hexpand(entidade, TRUE);
    add_css(entidade, "transaction-title");
    char moeda[64]; formatar_moeda(d->valor, moeda, sizeof(moeda));
    GtkWidget *valor = gtk_label_new(moeda);
    gtk_label_set_xalign(GTK_LABEL(valor), 1.0f);
    add_css(valor, "transaction-value");
    gtk_box_pack_start(GTK_BOX(topo), entidade, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(topo), valor, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(card), topo, FALSE, FALSE, 0);

    GtkWidget *data = gtk_label_new(d->data[0] ? d->data : "Data indisponível");
    gtk_label_set_xalign(GTK_LABEL(data), 0.0f);
    add_css(data, "page-subtitle");
    gtk_box_pack_start(GTK_BOX(card), data, FALSE, FALSE, 0);

    char detalhe[220];
    snprintf(detalhe, sizeof(detalhe), "Tipo de doação: %s   •   Método: %s",
             d->anonima ? "Doação Anônima" : "Doação Identificada", d->pix ? "Pix" : "Cartão de crédito");
    GtkWidget *meta = gtk_label_new(detalhe);
    gtk_label_set_xalign(GTK_LABEL(meta), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(meta), TRUE);
    add_css(meta, "info-value");
    gtk_box_pack_start(GTK_BOX(card), meta, FALSE, FALSE, 0);

    return card;
}

static void preencher_doacoes(void) {
    if (!H.box_doacoes) return;
    limpar_box(H.box_doacoes);
    DoacaoRegistro registros[500];
    int n = db_listar_doacoes_ong(H.ong_id, registros, 500);
    if (n <= 0) {
        gtk_box_pack_start(GTK_BOX(H.box_doacoes), estado_vazio("Sua ONG ainda não possui doações registradas. Quando houver contribuições, cada registro aparecerá aqui com data, valor, método e identificação compatível com a opção de anonimato."), FALSE, TRUE, 0);
    } else {
        char resumo[100]; snprintf(resumo, sizeof(resumo), "%d %s de doação", n, n == 1 ? "registro" : "registros");
        GtkWidget *contador = gtk_label_new(resumo);
        gtk_label_set_xalign(GTK_LABEL(contador), 0.0f);
        add_css(contador, "page-subtitle");
        gtk_box_pack_start(GTK_BOX(H.box_doacoes), contador, FALSE, TRUE, 0);
        for (int i = 0; i < n; i++)
            gtk_box_pack_start(GTK_BOX(H.box_doacoes), cartao_doacao(&registros[i], 1), FALSE, TRUE, 5);
    }
    gtk_widget_show_all(H.box_doacoes);
}

static void liberar_dados_desenho(gpointer data, GClosure *closure) {
    (void)closure;
    g_free(data);
}

typedef struct {
    double primeira;
    double segunda;
    GdkRGBA cor_primeira;
    GdkRGBA cor_segunda;
} BarraComparativaData;

typedef struct {
    DoacaoResumoMes meses[6];
    int quantidade;
    double max_total;
} GraficoMensalData;

static gboolean desenhar_barra_comparativa(GtkWidget *widget, cairo_t *cr, gpointer user_data) {
    BarraComparativaData *d = (BarraComparativaData *)user_data;
    GtkAllocation a;
    gtk_widget_get_allocation(widget, &a);
    double w = a.width, h = a.height;
    double total = d->primeira + d->segunda;
    double primeira = total > 0.0 ? w * d->primeira / total : w / 2.0;
    cairo_set_source_rgb(cr, 0.89, 0.92, 0.95);
    cairo_rectangle(cr, 0, 0, w, h);
    cairo_fill(cr);
    if (total > 0.0) {
        gdk_cairo_set_source_rgba(cr, &d->cor_primeira);
        cairo_rectangle(cr, 0, 0, primeira, h);
        cairo_fill(cr);
        gdk_cairo_set_source_rgba(cr, &d->cor_segunda);
        cairo_rectangle(cr, primeira, 0, w - primeira, h);
        cairo_fill(cr);
    }
    return FALSE;
}

static GtkWidget *criar_barra_comparativa(double primeira, double segunda) {
    GtkWidget *area = gtk_drawing_area_new();
    gtk_widget_set_size_request(area, -1, 16);
    gtk_widget_set_hexpand(area, TRUE);
    BarraComparativaData *d = g_new0(BarraComparativaData, 1);
    d->primeira = primeira;
    d->segunda = segunda;
    gdk_rgba_parse(&d->cor_primeira, "#0f766e");
    gdk_rgba_parse(&d->cor_segunda, "#1685d1");
    g_signal_connect_data(area, "draw", G_CALLBACK(desenhar_barra_comparativa), d,
                          liberar_dados_desenho, 0);
    return area;
}

static gboolean desenhar_amostra_legenda(GtkWidget *w, cairo_t *cr, gpointer data) {
    GdkRGBA *c = (GdkRGBA *)data;
    GtkAllocation a; gtk_widget_get_allocation(w, &a);
    gdk_cairo_set_source_rgba(cr, c); cairo_rectangle(cr, 0, 0, a.width, a.height); cairo_fill(cr);
    return FALSE;
}

static GtkWidget *linha_legenda(const char *nome, int quantidade, double percentual,
                                double total, const char *cor) {
    GtkWidget *linha = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *amostra = gtk_drawing_area_new();
    gtk_widget_set_size_request(amostra, 12, 12);
    GdkRGBA *rgba = g_new0(GdkRGBA, 1);
    gdk_rgba_parse(rgba, cor);
    g_signal_connect_data(amostra, "draw", G_CALLBACK(desenhar_amostra_legenda), rgba,
                          liberar_dados_desenho, 0);
    GtkWidget *lbl = gtk_label_new(NULL);
    char moeda[64], texto[180];
    formatar_moeda(total, moeda, sizeof(moeda));
    snprintf(texto, sizeof(texto), "%s — %d %s (%.1f%%) · %s", nome, quantidade,
             quantidade == 1 ? "doação" : "doações", percentual, moeda);
    gtk_label_set_text(GTK_LABEL(lbl), texto);
    gtk_label_set_xalign(GTK_LABEL(lbl), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(lbl), TRUE);
    add_css(lbl, "info-value");
    gtk_box_pack_start(GTK_BOX(linha), amostra, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(linha), lbl, TRUE, TRUE, 0);
    return linha;
}

static GtkWidget *cartao_comparativo(const char *titulo,
                                     const char *nome1, int qtd1, double pct1, double total1,
                                     const char *nome2, int qtd2, double pct2, double total2) {
    GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(card), 14);
    add_css(card, "info-card");
    GtkWidget *t = gtk_label_new(titulo);
    gtk_label_set_xalign(GTK_LABEL(t), 0.0f);
    add_css(t, "info-caption");
    gtk_box_pack_start(GTK_BOX(card), t, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(card), linha_legenda(nome1, qtd1, pct1, total1, "#0f766e"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(card), linha_legenda(nome2, qtd2, pct2, total2, "#1685d1"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(card), criar_barra_comparativa(pct1, pct2), FALSE, FALSE, 0);
    return card;
}

static gboolean desenhar_grafico_mensal(GtkWidget *widget, cairo_t *cr, gpointer user_data) {
    GraficoMensalData *d = (GraficoMensalData *)user_data;
    GtkAllocation a; gtk_widget_get_allocation(widget, &a);
    const double w = a.width, h = a.height;
    const double margem_esq = 48.0, margem_dir = 16.0, margem_topo = 28.0, margem_base = 48.0;
    const double area_h = h - margem_topo - margem_base;
    const double area_w = w - margem_esq - margem_dir;
    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 11.0);
    cairo_set_source_rgb(cr, 0.82, 0.86, 0.90);
    cairo_set_line_width(cr, 1.0);
    for (int k = 0; k <= 4; ++k) {
        double y = margem_topo + area_h * k / 4.0;
        cairo_move_to(cr, margem_esq, y); cairo_line_to(cr, w - margem_dir, y); cairo_stroke(cr);
    }
    if (d->quantidade <= 0) return FALSE;
    double passo = area_w / d->quantidade;
    double largura_barra = passo * 0.52;
    for (int i = 0; i < d->quantidade; ++i) {
        const DoacaoResumoMes *m = &d->meses[i];
        double proporcao = d->max_total > 0.0 ? m->total / d->max_total : 0.0;
        double bh = area_h * proporcao;
        double x = margem_esq + passo * i + (passo - largura_barra) / 2.0;
        double y = margem_topo + area_h - bh;
        cairo_set_source_rgb(cr, 0.0588, 0.4627, 0.4314);
        cairo_rectangle(cr, x, y, largura_barra, bh > 0 ? bh : 1.0); cairo_fill(cr);
        char valor[64], periodo[20];
        formatar_moeda(m->total, valor, sizeof(valor));
        /* Abrevia o valor no gráfico para não sobrepor colunas estreitas. */
        if (m->total >= 1000000.0) snprintf(valor, sizeof(valor), "%.1f mi", m->total / 1000000.0);
        else if (m->total >= 1000.0) snprintf(valor, sizeof(valor), "%.1f mil", m->total / 1000.0);
        cairo_set_source_rgb(cr, 0.07, 0.20, 0.24);
        cairo_text_extents_t ext; cairo_text_extents(cr, valor, &ext);
        cairo_move_to(cr, x + (largura_barra - ext.width) / 2.0, (y - 6.0 < 12.0 ? 12.0 : y - 6.0));
        cairo_show_text(cr, valor);
        snprintf(periodo, sizeof(periodo), "%s", m->periodo);
        cairo_text_extents(cr, periodo, &ext);
        cairo_move_to(cr, x + (largura_barra - ext.width) / 2.0, h - 24.0);
        cairo_show_text(cr, periodo);
        char qtd[32]; snprintf(qtd, sizeof(qtd), "%d %s", m->quantidade, m->quantidade == 1 ? "doação" : "doações");
        cairo_text_extents(cr, qtd, &ext);
        cairo_move_to(cr, x + (largura_barra - ext.width) / 2.0, h - 8.0);
        cairo_show_text(cr, qtd);
    }
    return FALSE;
}

static GtkWidget *criar_grafico_mensal(const DoacaoResumoMes *meses, int quantidade, double max_total) {
    GtkWidget *area = gtk_drawing_area_new();
    gtk_widget_set_size_request(area, 680, 240);
    gtk_widget_set_hexpand(area, TRUE);
    GraficoMensalData *d = g_new0(GraficoMensalData, 1);
    d->quantidade = quantidade > 6 ? 6 : quantidade;
    d->max_total = max_total;
    for (int i = 0; i < d->quantidade; ++i) d->meses[i] = meses[i];
    g_signal_connect_data(area, "draw", G_CALLBACK(desenhar_grafico_mensal), d,
                          liberar_dados_desenho, 0);
    return area;
}

static void preencher_indicadores(void) {
    if (!H.box_indicadores) return;
    limpar_box(H.box_indicadores);
    IndicadoresOng m;
    memset(&m, 0, sizeof(m));
    if (!db_indicadores_ong(H.ong_id, &m)) {
        gtk_box_pack_start(GTK_BOX(H.box_indicadores), estado_vazio("Não foi possível consultar os indicadores desta ONG."), FALSE, TRUE, 0);
        gtk_widget_show_all(H.box_indicadores);
        return;
    }

    GtkWidget *grid_principal = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(grid_principal), 12);
    gtk_grid_set_row_spacing(GTK_GRID(grid_principal), 12);
    GtkWidget *v_total = NULL, *v_qtd = NULL, *v_media = NULL;
    GtkWidget *c_total = card_metrica("TOTAL REGISTRADO", &v_total);
    GtkWidget *c_qtd = card_metrica("DOAÇÕES REGISTRADAS", &v_qtd);
    GtkWidget *c_media = card_metrica("MÉDIA POR DOAÇÃO", &v_media);
    char moeda[64]; formatar_moeda(m.total, moeda, sizeof(moeda));
    gtk_label_set_text(GTK_LABEL(v_total), moeda);
    char qtd[32]; snprintf(qtd, sizeof(qtd), "%d", m.quantidade);
    gtk_label_set_text(GTK_LABEL(v_qtd), qtd);
    formatar_moeda(m.quantidade ? m.total / m.quantidade : 0, moeda, sizeof(moeda));
    gtk_label_set_text(GTK_LABEL(v_media), moeda);
    gtk_grid_attach(GTK_GRID(grid_principal), c_total, 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid_principal), c_qtd, 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid_principal), c_media, 2, 0, 1, 1);
    gtk_widget_set_hexpand(c_total, TRUE); gtk_widget_set_hexpand(c_qtd, TRUE); gtk_widget_set_hexpand(c_media, TRUE);
    gtk_box_pack_start(GTK_BOX(H.box_indicadores), grid_principal, FALSE, TRUE, 0);

    double anon_pct = m.quantidade ? 100.0 * m.anonimas / m.quantidade : 0.0;
    double ident_pct = m.quantidade ? 100.0 * m.identificadas / m.quantidade : 0.0;
    double pix_pct = m.quantidade ? 100.0 * m.pix / m.quantidade : 0.0;
    double cartao_pct = m.quantidade ? 100.0 * m.cartao / m.quantidade : 0.0;
    gtk_box_pack_start(GTK_BOX(H.box_indicadores), titulo_separador("Identificação das doações"), FALSE, FALSE, 0);
    GtkWidget *card_identificacao = cartao_comparativo("Distribuição por tipo de doação",
        "Anônimas", m.anonimas, anon_pct, m.total_anonimas,
        "Identificadas", m.identificadas, ident_pct, m.total_identificadas);
    gtk_widget_set_hexpand(card_identificacao, TRUE);
    gtk_box_pack_start(GTK_BOX(H.box_indicadores), card_identificacao, FALSE, TRUE, 0);

    gtk_box_pack_start(GTK_BOX(H.box_indicadores), titulo_separador("Métodos de pagamento"), FALSE, FALSE, 0);
    GtkWidget *card_metodos = cartao_comparativo("Distribuição por método de pagamento",
        "Pix", m.pix, pix_pct, m.total_pix,
        "Cartão de crédito", m.cartao, cartao_pct, m.total_cartao);
    gtk_widget_set_hexpand(card_metodos, TRUE);
    gtk_box_pack_start(GTK_BOX(H.box_indicadores), card_metodos, FALSE, TRUE, 0);

    gtk_box_pack_start(GTK_BOX(H.box_indicadores), titulo_separador("Evolução mensal"), FALSE, FALSE, 0);
    DoacaoResumoMes meses[6];
    int n_meses = db_evolucao_mensal_ong(H.ong_id, meses, 6);
    if (n_meses <= 0) {
        gtk_box_pack_start(GTK_BOX(H.box_indicadores), estado_vazio("As contribuições mensais aparecerão aqui conforme forem registradas."), FALSE, TRUE, 0);
    } else {
        double max_mes = 0.0;
        for (int i = 0; i < n_meses; ++i) if (meses[i].total > max_mes) max_mes = meses[i].total;
        DoacaoResumoMes cronologico[6];
        int total_meses = n_meses > 6 ? 6 : n_meses;
        /* A consulta retorna do mais recente ao mais antigo; o gráfico exibe cronologicamente. */
        for (int i = 0; i < total_meses; ++i) cronologico[i] = meses[total_meses - 1 - i];
        GtkWidget *grafico = criar_grafico_mensal(cronologico, total_meses, max_mes);
        gtk_box_pack_start(GTK_BOX(H.box_indicadores), grafico, FALSE, TRUE, 0);
    }

    gtk_box_pack_start(GTK_BOX(H.box_indicadores), titulo_separador("Atividade recente"), FALSE, FALSE, 0);
    DoacaoRegistro recentes[4];
    int n_recentes = db_listar_doacoes_ong(H.ong_id, recentes, 4);
    if (n_recentes <= 0) {
        gtk_box_pack_start(GTK_BOX(H.box_indicadores), estado_vazio("As doações mais recentes aparecerão aqui."), FALSE, TRUE, 0);
    } else {
        for (int i = 0; i < n_recentes; ++i)
            gtk_box_pack_start(GTK_BOX(H.box_indicadores), cartao_doacao(&recentes[i], 1), FALSE, TRUE, 3);
    }
    gtk_widget_show_all(H.box_indicadores);
}

static void preencher_painel(void) {
    if (!H.pronto) return;
    OngInfo o;
    int qtd = 0;
    double total = 0;
    char moeda[64];
    if (db_buscar_ong(H.ong_id, &o)) {
        gtk_label_set_text(GTK_LABEL(H.lbl_painel_nome), o.razao);
        gtk_label_set_text(GTK_LABEL(H.lbl_painel_categoria), o.categoria);
        if (H.lbl_sidebar_nome) gtk_label_set_text(GTK_LABEL(H.lbl_sidebar_nome), o.razao);
    }
    db_resumo_ong(H.ong_id, &qtd, &total);
    formatar_moeda(total, moeda, sizeof(moeda));
    char num[48];
    snprintf(num, sizeof(num), "%d", qtd);
    gtk_label_set_text(GTK_LABEL(H.lbl_qtd_doacoes), num);
    gtk_label_set_text(GTK_LABEL(H.lbl_total), moeda);
}

static void preencher_perfil(void) {
    OngInfo o;
    if (!H.box_perfil || !db_buscar_ong(H.ong_id, &o)) return;
    limpar_box(H.box_perfil);
    H.box_fotos = NULL;
    char cnpj[32], telefone[32], cep[20], qtd_texto[40], moeda[64];
    int qtd = 0; double total = 0;
    formatar_cnpj(o.cnpj, cnpj, sizeof(cnpj));
    formatar_telefone(o.telefone, telefone, sizeof(telefone));
    if (strlen(o.cep) == 8) snprintf(cep, sizeof(cep), "%.5s-%.3s", o.cep, o.cep + 5);
    else snprintf(cep, sizeof(cep), "%s", o.cep);
    db_resumo_ong(H.ong_id, &qtd, &total);
    snprintf(qtd_texto, sizeof(qtd_texto), "%d", qtd);
    formatar_moeda(total, moeda, sizeof(moeda));

    GtkWidget *hero = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_container_set_border_width(GTK_CONTAINER(hero), 16);
    add_css(hero, "info-card");
    GtkWidget *nome = gtk_label_new(o.razao);
    gtk_label_set_xalign(GTK_LABEL(nome), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(nome), TRUE);
    add_css(nome, "section-title");
    GtkWidget *cat = gtk_label_new(o.categoria);
    gtk_label_set_xalign(GTK_LABEL(cat), 0.0f);
    add_css(cat, "page-subtitle");
    gtk_box_pack_start(GTK_BOX(hero), nome, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(hero), cat, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(H.box_perfil), hero, FALSE, TRUE, 0);
    H.box_fotos = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_set_halign(H.box_fotos, GTK_ALIGN_START);
    gtk_box_pack_start(GTK_BOX(H.box_perfil), titulo_separador("Fotos institucionais"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(H.box_perfil), H.box_fotos, FALSE, FALSE, 0);
    exibir_fotos_ong(H.box_fotos, H.ong_id, 230);

    gtk_box_pack_start(GTK_BOX(H.box_perfil), titulo_separador("Informações institucionais"), FALSE, FALSE, 0);
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
    gtk_grid_set_row_spacing(GTK_GRID(grid), 10);
    adicionar_campo_grid(GTK_GRID(grid), 0, 0, 1, "Razão social", o.razao);
    adicionar_campo_grid(GTK_GRID(grid), 1, 0, 1, "CNPJ", cnpj);
    adicionar_campo_grid(GTK_GRID(grid), 0, 1, 1, "Categoria de atuação", o.categoria);
    adicionar_campo_grid(GTK_GRID(grid), 1, 1, 1, "E-mail de contato", o.email);
    adicionar_campo_grid(GTK_GRID(grid), 0, 2, 1, "Telefone", telefone);
    adicionar_campo_grid(GTK_GRID(grid), 1, 2, 1, "CEP", cep);
    adicionar_campo_grid(GTK_GRID(grid), 0, 3, 2, "Endereço completo", o.endereco);
    adicionar_campo_grid(GTK_GRID(grid), 0, 4, 2, "História, missão e atividades", o.descricao);
    gtk_box_pack_start(GTK_BOX(H.box_perfil), grid, FALSE, TRUE, 0);

    gtk_box_pack_start(GTK_BOX(H.box_perfil), titulo_separador("Dados bancários da organização"), FALSE, FALSE, 0);
    GtkWidget *banc = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(banc), 10);
    gtk_grid_set_row_spacing(GTK_GRID(banc), 10);
    adicionar_campo_grid(GTK_GRID(banc), 0, 0, 1, "Chave Pix", o.pix);
    adicionar_campo_grid(GTK_GRID(banc), 1, 0, 1, "Banco", o.banco);
    adicionar_campo_grid(GTK_GRID(banc), 0, 1, 1, "Agência", o.agencia);
    adicionar_campo_grid(GTK_GRID(banc), 1, 1, 1, "Conta corrente", o.conta);
    gtk_box_pack_start(GTK_BOX(H.box_perfil), banc, FALSE, TRUE, 0);

    gtk_box_pack_start(GTK_BOX(H.box_perfil), titulo_separador("Resumo das contribuições"), FALSE, FALSE, 0);
    GtkWidget *resumo = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(resumo), 10);
    GtkWidget *v_qtd = NULL, *v_total = NULL;
    GtkWidget *c_qtd = card_metrica("DOAÇÕES REGISTRADAS", &v_qtd);
    GtkWidget *c_total = card_metrica("TOTAL REGISTRADO", &v_total);
    gtk_label_set_text(GTK_LABEL(v_qtd), qtd_texto);
    gtk_label_set_text(GTK_LABEL(v_total), moeda);
    gtk_grid_attach(GTK_GRID(resumo), c_qtd, 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(resumo), c_total, 1, 0, 1, 1);
    gtk_widget_set_hexpand(c_qtd, TRUE); gtk_widget_set_hexpand(c_total, TRUE);
    gtk_box_pack_start(GTK_BOX(H.box_perfil), resumo, FALSE, TRUE, 0);

    gtk_widget_show_all(H.box_perfil);
}

static void preencher_pagina_atual(void) {
    if (!H.pronto) return;
    const char *p = gtk_stack_get_visible_child_name(GTK_STACK(H.stack));
    if (!p) return;
    if (strcmp(p, "painel") == 0) preencher_painel();
    else if (strcmp(p, "perfil") == 0) preencher_perfil();
    else if (strcmp(p, "doacoes") == 0) preencher_doacoes();
    else if (strcmp(p, "indicadores") == 0) preencher_indicadores();
    else if (strcmp(p, "editar") == 0) {
        OngInfo o;
        if (db_buscar_ong(H.ong_id, &o)) {
            gtk_entry_set_text(GTK_ENTRY(H.e_razao), o.razao);
            char cnpj[32], telefone[32], cep[16], agencia[20], conta[24];
            formatar_cnpj(o.cnpj, cnpj, sizeof(cnpj));
            formatar_telefone(o.telefone, telefone, sizeof(telefone));
            if (strlen(o.cep) == 8) snprintf(cep, sizeof(cep), "%.5s-%.3s", o.cep, o.cep + 5);
            else snprintf(cep, sizeof(cep), "%s", o.cep);
            snprintf(agencia, sizeof(agencia), "%s", o.agencia);
            snprintf(conta, sizeof(conta), "%s", o.conta);
            gtk_entry_set_text(GTK_ENTRY(H.e_cnpj), cnpj);
            gtk_entry_set_text(GTK_ENTRY(H.e_categoria), o.categoria);
            gtk_entry_set_text(GTK_ENTRY(H.e_email), o.email);
            gtk_entry_set_text(GTK_ENTRY(H.e_tel), telefone);
            gtk_entry_set_text(GTK_ENTRY(H.e_cep), cep);
            gtk_entry_set_text(GTK_ENTRY(H.e_endereco), o.endereco);
            definir_texto(H.tv_descricao, o.descricao);
            gtk_entry_set_text(GTK_ENTRY(H.e_pix), o.pix);
            gtk_entry_set_text(GTK_ENTRY(H.e_banco), o.banco);
            gtk_entry_set_text(GTK_ENTRY(H.e_agencia), agencia);
            gtk_entry_set_text(GTK_ENTRY(H.e_conta), conta);
            gtk_entry_set_text(GTK_ENTRY(H.e_senha_atual), "");
            gtk_entry_set_text(GTK_ENTRY(H.e_senha_nova), "");
            gtk_entry_set_text(GTK_ENTRY(H.e_senha_conf), "");
            free_fotos_substitutas();
            gtk_label_set_text(GTK_LABEL(H.lbl_fotos_status), "Fotos atuais mantidas. Selecione de 2 a 10 para substituí-las.");
        }
    }
}

static void on_page_changed(GObject *obj, GParamSpec *pspec, gpointer data) {
    preencher_pagina_atual();
}
static void on_home_destroyed(GtkWidget *w, gpointer data) {
    H.pronto = 0;
    free_fotos_substitutas();
}
static void on_logout(GtkButton *button, gpointer data) {
    db_encerrar_sessao();
    navegar_para("tela_inicio", NULL);
}

static GtkWidget *pagina_painel(void) {
    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 18);
    gtk_container_set_border_width(GTK_CONTAINER(root), 18);
    H.lbl_painel_nome = gtk_label_new("Sua organização");
    gtk_label_set_xalign(GTK_LABEL(H.lbl_painel_nome), 0.0f);
    add_css(H.lbl_painel_nome, "page-title");
    H.lbl_painel_categoria = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(H.lbl_painel_categoria), 0.0f);
    add_css(H.lbl_painel_categoria, "page-subtitle");
    gtk_box_pack_start(GTK_BOX(root), H.lbl_painel_nome, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root), H.lbl_painel_categoria, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root), titulo_separador("Resumo das doações"), FALSE, FALSE, 0);
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(grid), 14);
    gtk_grid_set_row_spacing(GTK_GRID(grid), 14);
    GtkWidget *cartao_qtd = card_metrica("DOAÇÕES REGISTRADAS", &H.lbl_qtd_doacoes);
    GtkWidget *cartao_total = card_metrica("TOTAL ARRECADADO (REGISTRADO)", &H.lbl_total);
    gtk_widget_set_size_request(cartao_qtd, 190, 90);
    gtk_widget_set_size_request(cartao_total, 245, 90);
    gtk_grid_attach(GTK_GRID(grid), cartao_qtd, 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), cartao_total, 1, 0, 1, 1);
    gtk_widget_set_hexpand(grid, TRUE);
    gtk_box_pack_start(GTK_BOX(root), grid, FALSE, FALSE, 0);
    GtkWidget *atalhos = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *bdoacoes = gtk_button_new_with_label("Ver doações recebidas");
    GtkWidget *bindicadores = gtk_button_new_with_label("Ver relatórios e indicadores");
    g_signal_connect(bdoacoes, "clicked", G_CALLBACK(abrir_doacoes), NULL);
    g_signal_connect(bindicadores, "clicked", G_CALLBACK(abrir_indicadores), NULL);
    gtk_box_pack_start(GTK_BOX(atalhos), bdoacoes, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(atalhos), bindicadores, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root), atalhos, FALSE, FALSE, 0);
    return criar_pagina("Painel inicial", root);
}

static void abrir_doacoes(GtkButton *b, gpointer data) { gtk_stack_set_visible_child_name(GTK_STACK(H.stack), "doacoes"); }
static void abrir_indicadores(GtkButton *b, gpointer data) { gtk_stack_set_visible_child_name(GTK_STACK(H.stack), "indicadores"); }
static void abrir_editar(GtkButton *b, gpointer data) { gtk_stack_set_visible_child_name(GTK_STACK(H.stack), "editar"); }

static GtkWidget *pagina_perfil(void) {
    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    H.box_perfil = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_box_pack_start(GTK_BOX(root), H.box_perfil, FALSE, TRUE, 0);
    GtkWidget *btn_editar = gtk_button_new_with_label("Editar cadastro institucional");
    add_css(btn_editar, "primary-button");
    g_signal_connect(btn_editar, "clicked", G_CALLBACK(abrir_editar), NULL);
    gtk_widget_set_halign(btn_editar, GTK_ALIGN_START);
    gtk_box_pack_start(GTK_BOX(root), btn_editar, FALSE, FALSE, 0);
    return criar_pagina("Dados da ONG", root);
}

static GtkWidget *entry_labeled(GtkGrid *grid, const char *label, GtkWidget **entry, int row) {
    GtkWidget *l = gtk_label_new(label);
    gtk_label_set_xalign(GTK_LABEL(l), 0.0f);
    *entry = gtk_entry_new();
    gtk_widget_set_hexpand(*entry, TRUE);
    gtk_grid_attach(grid, l, 0, row, 1, 1);
    gtk_grid_attach(grid, *entry, 1, row, 1, 1);
    return *entry;
}

static void selecionar_fotos_substitutas(GtkButton *btn, gpointer data) {
    GtkWidget *dialog = gtk_file_chooser_dialog_new("Selecione as fotos da ONG", GTK_WINDOW(window),
        GTK_FILE_CHOOSER_ACTION_OPEN, "Cancelar", GTK_RESPONSE_CANCEL, "Selecionar", GTK_RESPONSE_ACCEPT, NULL);
    gtk_file_chooser_set_select_multiple(GTK_FILE_CHOOSER(dialog), TRUE);
    GtkFileFilter *filtro = gtk_file_filter_new();
    gtk_file_filter_set_name(filtro, "Imagens");
    gtk_file_filter_add_pixbuf_formats(filtro);
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(dialog), filtro);
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
        GSList *lista = gtk_file_chooser_get_filenames(GTK_FILE_CHOOSER(dialog));
        guint n = g_slist_length(lista);
        int invalida = 0;
        for (GSList *l = lista; l; l = l->next)
            if (!gdk_pixbuf_get_file_info((const char *)l->data, NULL, NULL)) invalida = 1;
        if (invalida || n < 2 || n > MAX_FOTOS) {
            char mensagem[180];
            snprintf(mensagem, sizeof(mensagem), "Selecione de 2 a %d arquivos de imagem válidos.", MAX_FOTOS);
            gtk_label_set_text(GTK_LABEL(H.lbl_fotos_status), mensagem);
            g_slist_free_full(lista, g_free);
        } else {
            free_fotos_substitutas();
            H.fotos_substitutas = lista;
            char mensagem[160];
            snprintf(mensagem, sizeof(mensagem), "%u %s %s; serão substituídas ao salvar.", n, n == 1 ? "imagem" : "imagens", n == 1 ? "selecionada" : "selecionadas");
            gtk_label_set_text(GTK_LABEL(H.lbl_fotos_status), mensagem);
        }
    }
    gtk_widget_destroy(dialog);
}

static int copiar_foto_editada(const char *origem, int ong_id, int idx, char *rel, size_t tam, char **destino) {
    char ext[12] = ".img";
    const char *ponto = strrchr(origem, '.');
    if (ponto && strlen(ponto) < sizeof(ext)) {
        snprintf(ext, sizeof(ext), "%s", ponto);
        for (char *p = ext; *p; ++p) if (*p >= 'A' && *p <= 'Z') *p = (char)(*p + 32);
    }
    char *pasta = g_build_filename(db_pasta_app(), "fotos", NULL);
    g_mkdir_with_parents(pasta, 0755);
    g_free(pasta);
    snprintf(rel, tam, "fotos/ong%d_%lld_%d%s", ong_id, (long long)g_get_real_time(), idx, ext);
    *destino = g_build_filename(db_pasta_app(), rel, NULL);
    GFile *src = g_file_new_for_path(origem);
    GFile *dst = g_file_new_for_path(*destino);
    GError *err = NULL;
    gboolean ok = g_file_copy(src, dst, G_FILE_COPY_NONE, NULL, NULL, NULL, &err);
    if (err) g_error_free(err);
    g_object_unref(src); g_object_unref(dst);
    return ok;
}

static void remover_fotos_antigas_ong(int ong_id, GSList *novas_copiadas) {
    char *pasta = g_build_filename(db_pasta_app(), "fotos", NULL);
    GDir *dir = g_dir_open(pasta, 0, NULL);
    if (!dir) { g_free(pasta); return; }
    char prefixo[40]; snprintf(prefixo, sizeof(prefixo), "ong%d_", ong_id);
    const char *nome;
    while ((nome = g_dir_read_name(dir)) != NULL) {
        if (!g_str_has_prefix(nome, prefixo)) continue;
        int manter = 0;
        for (GSList *l = novas_copiadas; l; l = l->next) {
            char *base = g_path_get_basename((const char *)l->data);
            if (g_strcmp0(base, nome) == 0) manter = 1;
            g_free(base);
            if (manter) break;
        }
        if (!manter) {
            char *caminho = g_build_filename(pasta, nome, NULL);
            g_remove(caminho);
            g_free(caminho);
        }
    }
    g_dir_close(dir);
    g_free(pasta);
}

static void salvar_edicao_ong(GtkButton *btn, gpointer data) {
    OngInfo o;
    memset(&o, 0, sizeof(o));
    char *descricao = ler_texto_view(H.tv_descricao);
    const char *razao = gtk_entry_get_text(GTK_ENTRY(H.e_razao));
    const char *cnpj = gtk_entry_get_text(GTK_ENTRY(H.e_cnpj));
    const char *cat = gtk_entry_get_text(GTK_ENTRY(H.e_categoria));
    const char *email = gtk_entry_get_text(GTK_ENTRY(H.e_email));
    const char *tel = gtk_entry_get_text(GTK_ENTRY(H.e_tel));
    const char *cep = gtk_entry_get_text(GTK_ENTRY(H.e_cep));
    const char *endereco = gtk_entry_get_text(GTK_ENTRY(H.e_endereco));
    const char *pix = gtk_entry_get_text(GTK_ENTRY(H.e_pix));
    const char *banco = gtk_entry_get_text(GTK_ENTRY(H.e_banco));
    const char *agencia = gtk_entry_get_text(GTK_ENTRY(H.e_agencia));
    const char *conta = gtk_entry_get_text(GTK_ENTRY(H.e_conta));
    char cnpj_l[24], tel_l[24], cep_l[12], ag_l[12], conta_l[24];
    remover_formatacao_numerica(cnpj, cnpj_l, sizeof(cnpj_l));
    remover_formatacao_numerica(tel, tel_l, sizeof(tel_l));
    remover_formatacao_numerica(cep, cep_l, sizeof(cep_l));
    remover_formatacao_numerica(agencia, ag_l, sizeof(ag_l));
    remover_formatacao_numerica(conta, conta_l, sizeof(conta_l));
    const char *problema = NULL;
    if (!*razao || !*cnpj || !*cat || !*email || !*tel || !*cep || !*endereco || !*descricao || !*pix || !*banco || !*agencia || !*conta)
        problema = "Preencha todos os campos obrigatórios do cadastro institucional.";
    else if (strlen(razao) < 3 || strlen(razao) > 120 || strlen(cat) > 80 || strlen(endereco) > 160 || contar_caracteres_sem_quebras(descricao) > 1500 || strlen(pix) > 80 || strlen(banco) > 80)
        problema = "Um dos campos ultrapassou o tamanho permitido. História, missão e atividades aceitam até 1.500 caracteres.";
    else if (!validar_cnpj(cnpj_l)) problema = "CNPJ deve conter exatamente 14 dígitos numéricos.";
    else if (!validar_email_estrito(email)) problema = "E-mail inválido.";
    else if (!validar_telefone(tel_l)) problema = "Telefone inválido. Informe DDD + número.";
    else if (!validar_cep(cep_l)) problema = "CEP inválido. Informe 8 dígitos.";
    else if (strlen(ag_l) != 4) problema = "Agência deve conter 4 dígitos.";
    else if (strlen(conta_l) < 4 || strlen(conta_l) > 18) problema = "Conta deve conter de 4 a 18 dígitos.";
    else if (H.fotos_substitutas && (g_slist_length(H.fotos_substitutas) < 2 || g_slist_length(H.fotos_substitutas) > MAX_FOTOS)) problema = "Selecione de 2 a 10 fotos para substituir as atuais.";

    const char *senha_atual = gtk_entry_get_text(GTK_ENTRY(H.e_senha_atual));
    const char *senha_nova = gtk_entry_get_text(GTK_ENTRY(H.e_senha_nova));
    const char *senha_conf = gtk_entry_get_text(GTK_ENTRY(H.e_senha_conf));
    int altera_senha = (*senha_atual || *senha_nova || *senha_conf);
    if (!problema && altera_senha) {
        int low=0,up=0,num=0,spec=0;
        validar_regras_senha(senha_nova,&low,&up,&num,&spec);
        if (!*senha_atual || !(strlen(senha_nova)>=8 && low && up && num && spec) || strcmp(senha_nova,senha_conf)!=0)
            problema = "Para alterar a senha, informe a senha atual e uma nova senha com 8+ caracteres, minúscula, maiúscula, número, símbolo e confirmação idêntica.";
    }
    if (problema) {
        mostrar_mensagem(GTK_MESSAGE_ERROR, problema);
        g_free(descricao);
        return;
    }
    o.id = H.ong_id;
    snprintf(o.razao,sizeof(o.razao),"%s",razao);
    snprintf(o.cnpj,sizeof(o.cnpj),"%s",cnpj_l);
    snprintf(o.categoria,sizeof(o.categoria),"%s",cat);
    snprintf(o.email,sizeof(o.email),"%s",email);
    snprintf(o.telefone,sizeof(o.telefone),"%s",tel_l);
    snprintf(o.cep,sizeof(o.cep),"%s",cep_l);
    snprintf(o.endereco,sizeof(o.endereco),"%s",endereco);
    snprintf(o.descricao,sizeof(o.descricao),"%s",descricao);
    snprintf(o.pix,sizeof(o.pix),"%s",pix);
    snprintf(o.banco,sizeof(o.banco),"%s",banco);
    snprintf(o.agencia,sizeof(o.agencia),"%s",ag_l);
    snprintf(o.conta,sizeof(o.conta),"%s",conta_l);
    g_free(descricao);

    /* Copia novas imagens antes da transação, usando nomes novos para que as fotos
       atuais continuem válidas se qualquer parte do salvamento falhar. */
    GSList *novas_copiadas = NULL;
    int falhou = 0, idx = 1;
    if (H.fotos_substitutas) {
        for (GSList *l=H.fotos_substitutas; l && !falhou; l=l->next,idx++) {
            char rel[TAM_CAMINHO]; char *destino = NULL;
            if (copiar_foto_editada((const char *)l->data,H.ong_id,idx,rel,sizeof(rel),&destino)) {
                novas_copiadas = g_slist_append(novas_copiadas,destino);
            } else { g_free(destino); falhou=1; }
        }
    }
    if (falhou) {
        for (GSList *l=novas_copiadas;l;l=l->next) g_remove((const char *)l->data);
        g_slist_free_full(novas_copiadas,g_free);
        mostrar_mensagem(GTK_MESSAGE_ERROR,"Não foi possível copiar uma ou mais imagens. As informações anteriores foram preservadas.");
        return;
    }

    char erro[300]="";
    if (!db_iniciar_transacao()) {
        for (GSList *l=novas_copiadas;l;l=l->next) g_remove((const char *)l->data);
        g_slist_free_full(novas_copiadas,g_free);
        mostrar_mensagem(GTK_MESSAGE_ERROR, db_ultimo_erro());
        return;
    }
    int ok = db_atualizar_ong(H.ong_id,&o,erro,sizeof(erro));
    if (ok && H.fotos_substitutas) {
        ok = db_apagar_fotos_ong(H.ong_id);
        idx = 1;
        for (GSList *l=H.fotos_substitutas; ok && l; l=l->next,idx++) {
            char rel[TAM_CAMINHO]; char *destino = NULL;
            /* Reconstroi o caminho relativo a partir do destino copiado. */
            if (idx <= g_slist_length(novas_copiadas)) {
                GSList *it = g_slist_nth(novas_copiadas, idx-1);
                destino = (char *)it->data;
                char *base = g_path_get_basename(destino);
                snprintf(rel,sizeof(rel),"fotos/%s",base ? base : "");
                g_free(base);
                if (!db_inserir_foto(H.ong_id,rel)) ok=0;
            } else ok=0;
        }
    }
    if (ok && altera_senha) ok = db_alterar_senha(1,H.ong_id,senha_atual,senha_nova,erro,sizeof(erro));
    if (!ok || !db_confirmar()) {
        db_desfazer();
        for (GSList *l=novas_copiadas;l;l=l->next) g_remove((const char *)l->data);
        g_slist_free_full(novas_copiadas,g_free);
        mostrar_mensagem(GTK_MESSAGE_ERROR, erro[0] ? erro : "Não foi possível concluir as alterações; os dados anteriores foram preservados.");
        return;
    }
    if (H.fotos_substitutas) remover_fotos_antigas_ong(H.ong_id, novas_copiadas);
    g_slist_free_full(novas_copiadas,g_free);
    free_fotos_substitutas();
    gtk_entry_set_text(GTK_ENTRY(H.e_senha_atual),"");
    gtk_entry_set_text(GTK_ENTRY(H.e_senha_nova),"");
    gtk_entry_set_text(GTK_ENTRY(H.e_senha_conf),"");
    gtk_label_set_text(GTK_LABEL(H.lbl_fotos_status),"Cadastro atualizado com sucesso.");
    H.nome[0]='\0'; snprintf(H.nome,sizeof(H.nome),"%s",o.razao);
    if (H.lbl_sidebar_nome) gtk_label_set_text(GTK_LABEL(H.lbl_sidebar_nome), H.nome);
    mostrar_mensagem(GTK_MESSAGE_INFO,"Cadastro da ONG atualizado com sucesso.");
    preencher_painel();
}

static GtkWidget *pagina_editar(void) {
    GtkWidget *sc = gtk_scrolled_window_new(NULL,NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc),GTK_POLICY_AUTOMATIC,GTK_POLICY_AUTOMATIC);
    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL,12);
    gtk_container_set_border_width(GTK_CONTAINER(root),16);
    gtk_box_pack_start(GTK_BOX(root),gtk_label_new("Atualize os dados da sua organização. Os campos do cadastro original continuam disponíveis."),FALSE,FALSE,0);
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid),8); gtk_grid_set_column_spacing(GTK_GRID(grid),12);
    entry_labeled(GTK_GRID(grid),"Razão social:",&H.e_razao,0);
    entry_labeled(GTK_GRID(grid),"CNPJ:",&H.e_cnpj,1);
    entry_labeled(GTK_GRID(grid),"Categoria:",&H.e_categoria,2);
    entry_labeled(GTK_GRID(grid),"E-mail:",&H.e_email,3);
    entry_labeled(GTK_GRID(grid),"Telefone:",&H.e_tel,4);
    entry_labeled(GTK_GRID(grid),"CEP:",&H.e_cep,5);
    entry_labeled(GTK_GRID(grid),"Endereço completo:",&H.e_endereco,6);
    entry_labeled(GTK_GRID(grid),"Chave Pix:",&H.e_pix,7);
    entry_labeled(GTK_GRID(grid),"Banco:",&H.e_banco,8);
    entry_labeled(GTK_GRID(grid),"Agência:",&H.e_agencia,9);
    entry_labeled(GTK_GRID(grid),"Conta:",&H.e_conta,10);
    g_signal_connect(H.e_cnpj,"changed",G_CALLBACK(aplicar_mascara_cnpj),NULL);
    g_signal_connect(H.e_tel,"changed",G_CALLBACK(aplicar_mascara_telefone),NULL);
    g_signal_connect(H.e_cep,"changed",G_CALLBACK(aplicar_mascara_cep),NULL);
    g_signal_connect(H.e_agencia,"changed",G_CALLBACK(aplicar_mascara_agencia),NULL);
    g_signal_connect(H.e_conta,"changed",G_CALLBACK(aplicar_mascara_conta),NULL);
    gtk_box_pack_start(GTK_BOX(root),grid,FALSE,FALSE,0);
    gtk_box_pack_start(GTK_BOX(root),titulo_separador("História, missão e atividades"),FALSE,FALSE,0);
    H.tv_descricao = gtk_text_view_new();
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(H.tv_descricao),GTK_WRAP_WORD_CHAR);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(H.tv_descricao),8);
    gtk_text_view_set_right_margin(GTK_TEXT_VIEW(H.tv_descricao),8);
    GtkWidget *dsc = gtk_scrolled_window_new(NULL,NULL); gtk_widget_set_size_request(dsc,-1,120);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(dsc),GTK_POLICY_AUTOMATIC,GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(dsc),H.tv_descricao);
    gtk_box_pack_start(GTK_BOX(root),dsc,FALSE,FALSE,0);
    H.lbl_desc_count=gtk_label_new("0 / 1.500 caracteres");
    gtk_label_set_xalign(GTK_LABEL(H.lbl_desc_count),1.0f);
    gtk_widget_set_halign(H.lbl_desc_count,GTK_ALIGN_END);
    gtk_box_pack_start(GTK_BOX(root),H.lbl_desc_count,FALSE,FALSE,0);
    configurar_contador_texto(H.tv_descricao,H.lbl_desc_count,1500);
    gtk_box_pack_start(GTK_BOX(root),titulo_separador("Fotos institucionais"),FALSE,FALSE,0);
    GtkWidget *linha_fotos = gtk_box_new(GTK_ORIENTATION_HORIZONTAL,8);
    GtkWidget *btn_fotos = gtk_button_new_with_label("Substituir fotos (2 a 10)");
    H.lbl_fotos_status = gtk_label_new("Fotos atuais mantidas.");
    gtk_label_set_xalign(GTK_LABEL(H.lbl_fotos_status),0.0f);
    g_signal_connect(btn_fotos,"clicked",G_CALLBACK(selecionar_fotos_substitutas),NULL);
    gtk_box_pack_start(GTK_BOX(linha_fotos),btn_fotos,FALSE,FALSE,0);
    gtk_box_pack_start(GTK_BOX(linha_fotos),H.lbl_fotos_status,TRUE,TRUE,0);
    gtk_box_pack_start(GTK_BOX(root),linha_fotos,FALSE,FALSE,0);
    gtk_box_pack_start(GTK_BOX(root),titulo_separador("Alterar senha (opcional)"),FALSE,FALSE,0);
    GtkWidget *gp = gtk_grid_new(); gtk_grid_set_row_spacing(GTK_GRID(gp),8); gtk_grid_set_column_spacing(GTK_GRID(gp),12);
    entry_labeled(GTK_GRID(gp),"Senha atual:",&H.e_senha_atual,0);
    entry_labeled(GTK_GRID(gp),"Nova senha:",&H.e_senha_nova,1);
    entry_labeled(GTK_GRID(gp),"Confirmar nova senha:",&H.e_senha_conf,2);
    gtk_entry_set_visibility(GTK_ENTRY(H.e_senha_atual),FALSE);
    gtk_entry_set_visibility(GTK_ENTRY(H.e_senha_nova),FALSE);
    gtk_entry_set_visibility(GTK_ENTRY(H.e_senha_conf),FALSE);
    gtk_box_pack_start(GTK_BOX(root),gp,FALSE,FALSE,0);
    GtkWidget *btn_salvar = gtk_button_new_with_label("Salvar alterações"); add_css(btn_salvar,"primary-button");
    g_signal_connect(btn_salvar,"clicked",G_CALLBACK(salvar_edicao_ong),NULL);
    gtk_widget_set_halign(btn_salvar,GTK_ALIGN_START);
    gtk_box_pack_start(GTK_BOX(root),btn_salvar,FALSE,FALSE,0);
    gtk_container_add(GTK_CONTAINER(sc),root);
    return criar_pagina("Editar cadastro",sc);
}

static GtkWidget *pagina_doacoes(void) {
    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    GtkWidget *nota = gtk_label_new("Acompanhe as contribuições registradas para sua organização. A identidade de doadores anônimos não é exibida.");
    gtk_label_set_line_wrap(GTK_LABEL(nota), TRUE);
    gtk_label_set_xalign(GTK_LABEL(nota), 0.0f);
    add_css(nota, "page-subtitle");
    gtk_box_pack_start(GTK_BOX(root), nota, FALSE, FALSE, 0);
    H.box_doacoes = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_box_pack_start(GTK_BOX(root), H.box_doacoes, FALSE, TRUE, 0);
    return criar_pagina("Doações recebidas", root);
}

static GtkWidget *pagina_indicadores(void) {
    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    GtkWidget *nota = gtk_label_new("Indicadores visuais calculados exclusivamente com os registros de doação destinados à ONG autenticada.");
    gtk_label_set_xalign(GTK_LABEL(nota), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(nota), TRUE);
    add_css(nota, "page-subtitle");
    gtk_box_pack_start(GTK_BOX(root), nota, FALSE, FALSE, 0);
    H.box_indicadores = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_box_pack_start(GTK_BOX(root), H.box_indicadores, FALSE, TRUE, 0);
    return criar_pagina("Relatórios e indicadores", root);
}

GtkWidget *build_tela_home_ong(int ong_id, const char *nome_ong) {
    H.pronto = 0;
    H.ong_id = ong_id;
    snprintf(H.nome,sizeof(H.nome),"%s",(nome_ong && *nome_ong) ? nome_ong : "ONG");
    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_HORIZONTAL,0);
    H.stack = gtk_stack_new();
    gtk_stack_set_transition_type(GTK_STACK(H.stack),GTK_STACK_TRANSITION_TYPE_CROSSFADE);
    gtk_widget_set_hexpand(H.stack,TRUE);
    gtk_stack_add_titled(GTK_STACK(H.stack),pagina_painel(),"painel","Painel inicial");
    gtk_stack_add_titled(GTK_STACK(H.stack),pagina_perfil(),"perfil","Dados da ONG");
    gtk_stack_add_titled(GTK_STACK(H.stack),pagina_editar(),"editar","Editar cadastro");
    gtk_stack_add_titled(GTK_STACK(H.stack),pagina_doacoes(),"doacoes","Doações recebidas");
    gtk_stack_add_titled(GTK_STACK(H.stack),pagina_indicadores(),"indicadores","Relatórios e indicadores");

    GtkWidget *left = gtk_box_new(GTK_ORIENTATION_VERTICAL,10);
    gtk_widget_set_size_request(left,245,-1); add_css(left,"sidebar");
    H.lbl_sidebar_nome = gtk_label_new(H.nome); gtk_label_set_line_wrap(GTK_LABEL(H.lbl_sidebar_nome),TRUE);
    gtk_label_set_xalign(GTK_LABEL(H.lbl_sidebar_nome),0.0f); add_css(H.lbl_sidebar_nome,"sidebar-title");
    GtkWidget *perfil_tipo = gtk_label_new("Área da organização"); gtk_label_set_xalign(GTK_LABEL(perfil_tipo),0.0f);
    add_css(perfil_tipo,"sidebar-subtitle");
    GtkWidget *sidebar = gtk_stack_sidebar_new(); gtk_stack_sidebar_set_stack(GTK_STACK_SIDEBAR(sidebar),GTK_STACK(H.stack));
    gtk_widget_set_vexpand(sidebar,TRUE);
    GtkWidget *sair = gtk_button_new_with_label("Sair da conta"); add_css(sair,"logout-button");
    g_signal_connect(sair,"clicked",G_CALLBACK(on_logout),NULL);
    GtkWidget *marca = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(marca), criar_logo_hopebridge(38), FALSE, FALSE, 0);
    GtkWidget *nome_marca = gtk_label_new("HopeBridge");
    gtk_label_set_xalign(GTK_LABEL(nome_marca), 0.0f);
    add_css(nome_marca, "brand-title");
    gtk_box_pack_start(GTK_BOX(marca), nome_marca, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(left), marca, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(left),H.lbl_sidebar_nome,FALSE,FALSE,0);
    gtk_box_pack_start(GTK_BOX(left),perfil_tipo,FALSE,FALSE,0);
    gtk_box_pack_start(GTK_BOX(left),sidebar,TRUE,TRUE,0);
    gtk_box_pack_start(GTK_BOX(left),sair,FALSE,FALSE,0);
    gtk_box_pack_start(GTK_BOX(root),left,FALSE,FALSE,0);
    gtk_box_pack_start(GTK_BOX(root),gtk_separator_new(GTK_ORIENTATION_VERTICAL),FALSE,FALSE,0);
    gtk_box_pack_start(GTK_BOX(root),H.stack,TRUE,TRUE,0);
    /* Liga os atalhos depois que stack foi criado. */
    g_signal_connect(root,"destroy",G_CALLBACK(on_home_destroyed),NULL);
    g_signal_connect(H.stack,"notify::visible-child-name",G_CALLBACK(on_page_changed),NULL);
    H.pronto = 1;
    gtk_stack_set_visible_child_name(GTK_STACK(H.stack),"painel");
    preencher_painel();
    return root;
}
