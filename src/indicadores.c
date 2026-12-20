#include "indicadores.h"
#include <math.h>
#include <stdio.h>

int validar_valor_doacao(double valor, char *erro, size_t tam) {
    if (!isfinite(valor)) {
        if (erro && tam) snprintf(erro, tam, "Informe um valor numérico válido.");
        return 0;
    }
    if (valor <= 0.0) {
        if (erro && tam) snprintf(erro, tam, "O valor da doação deve ser maior que zero.");
        return 0;
    }
    return 1;
}

void formatar_moeda(double valor, char *saida, size_t tam) {
    if (!saida || tam == 0) return;
    char tmp[64];
    snprintf(tmp, sizeof(tmp), "%.2f", fabs(valor));
    char *ponto = tmp;
    while (*ponto && *ponto != '.') ponto++;
    if (!*ponto) {
        snprintf(saida, tam, "R$ %.2f", valor);
        return;
    }
    int inteiros = (int)(ponto - tmp);
    char res[96];
    size_t j = 0;
    if (valor < 0 && !(inteiros == 1 && tmp[0] == '0' && ponto[1] == '0' && ponto[2] == '0'))
        res[j++] = '-';
    for (int i = 0; i < inteiros && j + 5 < sizeof(res); i++) {
        res[j++] = tmp[i];
        int faltam = inteiros - 1 - i;
        if (faltam > 0 && faltam % 3 == 0) res[j++] = '.';
    }
    res[j++] = ',';
    res[j++] = ponto[1] ? ponto[1] : '0';
    res[j++] = ponto[2] ? ponto[2] : '0';
    res[j] = '\0';
    snprintf(saida, tam, "R$ %s", res);
}

const char *TEXTO_ETICA =
    "RESPONSABILIDADE NO USO DOS DADOS\n"
    "\n"
    "QUAIS DADOS SÃO ARMAZENADOS\n"
    "  Doadores: nome, tipo de pessoa, CPF/CNPJ, e-mail e telefone informados no cadastro.\n"
    "  ONGs: razão social, CNPJ, categoria, e-mail, telefone, endereço, descrição,\n"
    "  chave Pix, dados bancários e referências às imagens institucionais.\n"
    "  Doações: ONG destinatária, conta do doador, valor, tipo de contribuição,\n"
    "  método de pagamento escolhido e data/hora do registro.\n"
    "  Senhas são armazenadas como hash, nunca em texto puro.\n"
    "\n"
    "PARA QUE OS DADOS SÃO UTILIZADOS\n"
    "  Os dados cadastrais permitem identificar a conta e exibir o perfil da ONG.\n"
    "  Os registros de doações alimentam o histórico do doador e os indicadores da ONG.\n"
    "  Cada conta acessa apenas as funcionalidades e os dados correspondentes ao perfil.\n"
    "\n"
    "PRIVACIDADE E DOAÇÕES ANÔNIMAS\n"
    "  Uma contribuição marcada como anônima mantém a associação interna necessária\n"
    "  ao histórico do doador, mas a identidade não aparece na lista de doações da ONG.\n"
    "  As informações bancárias completas da ONG não são exibidas na exploração pública.\n"
    "\n"
    "REGISTROS E INDICADORES\n"
    "  Os históricos e relatórios organizam as contribuições cadastradas na plataforma.\n"
    "  Os indicadores são calculados a partir dos registros associados a cada organização.\n";
