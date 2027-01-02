#include "ClassRemanejamento.h"
#include "ClassException.h"
#include "DateTextCtrl.h"
#include "Util.h"
#include <algorithm>
#include <set>

static wxString Dinheiro(const Decimal& valor)
{
    return FormatarNumero(valor.Texto(2), 2);
}

static wxString DataNaTela(const wxString& iso)
{
    return iso.empty() ? wxString() : DateTextCtrl::DataParaTexto(DateTextCtrl::DataDoJson(iso));
}

static Decimal LerDecimal(const wxString& texto)
{
    Decimal valor;
    Decimal::Ler(texto, valor); // vazio e zero
    return valor;
}

wxString ClassRemanejamento::SqlUsuario(void) const
{
    return database.Usuario() > 0 ? wxString::Format("%lld", database.Usuario()) : wxString("NULL");
}

wxString ClassRemanejamento::SqlEditado(void) const
{
    return "u_edit = " + SqlUsuario() + ", ts_edit = " + database.SqlAgora();
}

wxString ClassRemanejamento::SqlExcluido(void) const
{
    return "u_delete = " + SqlUsuario() + ", ts_delete = " + database.SqlAgora();
}

wxString ClassRemanejamento::Lista(const std::vector<wxString>& ids) const
{
    if (ids.empty()) {
        throw ERPException(L"Escolha antes as contas que vão ser remanejadas.");
    }
    wxString lista;
    for (const wxString& id : ids) {
        lista += (lista.empty() ? "" : ", ") + database.Escapar(id);
    }
    return "(" + lista + ")";
}

ClassRemanejamento::Antigas ClassRemanejamento::Ler(const std::vector<wxString>& ids) const
{
    const DataSet dados = database.Execute("SELECT m.id, m.data_vencimento, m.valor, m.parcela, m.parcelas, m.documento, m.historico, p.nome, m.tipo, "
        "m.id_pessoa, m.id_empresa, m.id_pedido_compra FROM movimento_financeiro m LEFT JOIN pessoa p ON p.id = m.id_pessoa WHERE m.u_delete IS NULL AND "
        "m.data_pagto IS NULL AND m.tipo IN ('P', 'R') AND m.id IN " + Lista(ids) + " ORDER BY m.data_vencimento, m.id");
    if (dados.linhas.size() != std::set<wxString>(ids.begin(), ids.end()).size()) {
        throw ERPException(L"Uma destas contas já foi paga, recebida ou excluída. Só dá para remanejar as que estão em aberto.");
    }
    Antigas antigas;
    antigas.pessoa = dados.linhas[0][7];
    antigas.pagar = dados.linhas[0][8] == "P";
    antigas.tabela.colunas = { { "id", true, L"Código" }, { "vencimento", false, "Vencimento" }, { "valor", true, "Valor" }, { "parcela", false, "Parcela" },
        { "documento", false, "Documento" }, { "historico", false, L"Histórico" } };
    for (const auto& linha : dados.linhas) {
        if (!linha[11].empty()) {
            throw ERPException(wxString::Format(L"A conta %s é do adiantamento do pedido de compra %s, e não pode ser remanejada.", linha[0], linha[11]));
        }
        for (const size_t coluna : { 8, 9, 10 }) {
            if (linha[coluna] != dados.linhas[0][coluna]) {
                throw ERPException(L"As contas remanejadas juntas precisam ser da mesma pessoa e da mesma empresa.");
            }
        }
        const Decimal valor = antigas.pagar ? -LerDecimal(linha[2]) : LerDecimal(linha[2]);
        antigas.ids.push_back(linha[0]);
        antigas.aberto += valor;
        antigas.tabela.linhas.push_back({ linha[0], DataNaTela(linha[1]), Dinheiro(valor), linha[4] == "1" ? wxString() : linha[3] + " de " + linha[4],
            linha[5], linha[6] });
    }
    return antigas;
}

std::map<ClassRemanejamento::Classificacao, Decimal> ClassRemanejamento::Classificar(const Antigas& antigas) const
{
    std::map<Classificacao, Decimal> valores;
    for (const auto& linha : database.Execute("SELECT COALESCE(r.id_plano_contas, m.id_plano_contas), COALESCE(r.id_centro_custo, m.id_centro_custo), "
        "ABS(m.valor), COALESCE(r.percentual, 100) FROM movimento_financeiro m LEFT JOIN movimento_financeiro_rateio r ON r.id_movimento_financeiro = m.id "
        "AND r.u_delete IS NULL WHERE m.id IN " + Lista(antigas.ids)).linhas) {
        valores[{ linha[0], linha[1] }] += LerDecimal(linha[2]) * LerDecimal(linha[3]) / Decimal(100);
    }
    return valores;
}

std::vector<std::pair<ClassRemanejamento::Classificacao, Decimal>> ClassRemanejamento::Percentuais(const std::map<Classificacao, Decimal>& valores)
{
    Decimal total, soma;
    for (const auto& valor : valores) {
        total += valor.second;
    }
    std::vector<std::pair<Classificacao, Decimal>> percentuais;
    for (const auto& valor : valores) {
        const Decimal percentual = (valor.second * Decimal(100) / total).Arredondar(2);
        if (percentual.Sinal() > 0) {
            percentuais.push_back({ valor.first, percentual });
            soma += percentual;
        }
    }
    const auto maior = std::max_element(percentuais.begin(), percentuais.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
    maior->second = maior->second + Decimal(100) - soma; // o que o arredondamento deixou
    return percentuais;
}

wxString ClassRemanejamento::Remanejar(const Pedido& pedido)
{
    const wxString lista = Lista(pedido.ids);
    if (pedido.acrescimo.Sinal() < 0 || pedido.desconto.Sinal() < 0) {
        throw ERPException(L"O valor não pode ser negativo.");
    }
    if (pedido.acrescimo.Sinal() > 0 && pedido.desconto.Sinal() > 0) {
        throw ERPException(L"Informe o acréscimo ou o desconto, e não os dois.");
    }
    Transacao transacao(database);
    // Antes de ler: prende os registros, para outra pessoa nao baixar os mesmos ao mesmo tempo.
    database.Execute("UPDATE movimento_financeiro SET " + SqlEditado() + " WHERE u_delete IS NULL AND id IN " + lista);
    const Antigas antigas = Ler(pedido.ids);
    if (antigas.aberto != pedido.aberto) {
        throw ERPException(L"Uma destas contas mudou enquanto esta tela estava aberta. Feche e abra de novo.");
    }
    Decimal soma;
    for (const ClassParcelas::Parcela& parcela : pedido.parcelas) {
        if (parcela.valor.Sinal() <= 0) {
            throw ERPException(L"O valor de cada conta nova precisa ser maior que zero.");
        }
        soma += parcela.valor;
    }
    const Decimal total = antigas.aberto + pedido.acrescimo - pedido.desconto;
    if (pedido.parcelas.empty() || soma != total) {
        throw ERPException(wxString::Format(L"A soma das contas novas é %s, e precisa ser %s.", Dinheiro(soma), Dinheiro(total)));
    }

    // O que e igual em todas as antigas passa para as novas. A emissao e a mais nova, para o resultado continuar no mes
    // em que a venda ou a compra aconteceu.
    static const std::vector<wxString> COMUNS = { "id_conta_corrente", "id_forma_pagamento", "id_carteira", "id_nota_fiscal" };
    wxString nomes, comuns;
    for (const wxString& coluna : COMUNS) {
        nomes += ", " + coluna;
        comuns += ", CASE WHEN COUNT(*) = COUNT(" + coluna + ") AND MIN(" + coluna + ") = MAX(" + coluna + ") THEN MIN(" + coluna + ") END";
    }
    const wxString emissao = database.Execute("SELECT MAX(data_emissao) FROM movimento_financeiro WHERE id IN " + lista).linhas[0][0].Left(10);
    if (pedido.parcelas[0].vencimento < emissao) { // em ISO, a ordem do texto e a das datas
        throw ERPException(wxString::Format(L"O vencimento não pode ser antes da emissão das contas, em %s.", DataNaTela(emissao)));
    }

    std::map<Classificacao, Decimal> valores = Classificar(antigas);
    if (pedido.acrescimo.Sinal() > 0) {
        const wxString plano = financeiro.PlanoDoAjuste(antigas.pagar ? "JP" : "JR");
        if (!plano.empty()) { // sem uma conta para os juros no plano, ele fica nas das contas antigas
            const wxString centro = valores.size() == 1 ? valores.begin()->first.second : wxString();
            valores[{ plano, centro }] += pedido.acrescimo;
        }
    }
    const std::vector<std::pair<Classificacao, Decimal>> rateio = Percentuais(valores);
    const auto id_ou_nulo = [](const wxString& id) { return id.empty() ? wxString("NULL") : id; };
    const Classificacao unica = rateio.size() == 1 ? rateio[0].first : Classificacao();
    database.Execute("INSERT INTO movimento_financeiro(tipo, valor, data_emissao, id_empresa, id_pessoa, id_plano_contas, id_centro_custo, documento, "
        "historico, u_insert, ts_insert" + nomes + ") SELECT MIN(tipo), 0, MAX(data_emissao), MIN(id_empresa), MIN(id_pessoa), " + id_ou_nulo(unica.first) +
        ", " + id_ou_nulo(unica.second) + ", " + database.Escapar(pedido.documento) + ", " + database.Escapar(pedido.historico) + ", " + SqlUsuario() +
        ", " + database.SqlAgora() + comuns + " FROM movimento_financeiro WHERE id IN " + lista);
    const wxString primeira = wxString::Format("%lld", database.UltimoId());
    if (rateio.size() > 1) {
        for (const auto& parte : rateio) {
            database.Execute("INSERT INTO movimento_financeiro_rateio(id_movimento_financeiro, id_plano_contas, id_centro_custo, percentual, u_insert, "
                "ts_insert) VALUES(" + primeira + ", " + id_ou_nulo(parte.first.first) + ", " + id_ou_nulo(parte.first.second) + ", " + parte.second.Texto(2) +
                ", " + SqlUsuario() + ", " + database.SqlAgora() + ")");
        }
    }
    std::vector<ClassParcelas::Parcela> parcelas = pedido.parcelas;
    if (antigas.pagar) {
        for (ClassParcelas::Parcela& parcela : parcelas) {
            parcela.valor = -parcela.valor;
        }
    }
    financeiro.IncluirParcelas(primeira, parcelas);
    for (const wxString& antiga : antigas.ids) {
        database.Execute("INSERT INTO movimento_financeiro_remanejado(id_antigo, id_novo, u_insert, ts_insert) VALUES(" + antiga + ", " + primeira + ", " +
            SqlUsuario() + ", " + database.SqlAgora() + ")");
    }
    database.Execute("UPDATE movimento_financeiro SET " + SqlExcluido() + " WHERE id IN " + lista);
    transacao.Confirmar();
    return primeira;
}

wxString ClassRemanejamento::Origem(const wxString& id) const
{
    const DataSet dados = database.Execute("SELECT m.id_primeira_parcela FROM movimento_financeiro m WHERE m.id = " + database.Escapar(id) +
        " AND EXISTS(SELECT 1 FROM movimento_financeiro_remanejado r WHERE r.u_delete IS NULL AND r.id_novo = m.id_primeira_parcela)");
    return dados.linhas.empty() ? wxString() : dados.linhas[0][0];
}

DataSet ClassRemanejamento::Contas(const wxString& primeira) const
{
    const wxString nova = database.Escapar(primeira);
    DataSet dados = database.Execute("SELECT 'Antiga', m.id, m.data_vencimento, m.valor, m.data_pagto, m.documento, m.historico, 0 AS ordem FROM "
        "movimento_financeiro m WHERE m.id IN (SELECT id_antigo FROM movimento_financeiro_remanejado WHERE u_delete IS NULL AND id_novo = " + nova +
        ") UNION ALL SELECT 'Nova', m.id, m.data_vencimento, m.valor, m.data_pagto, m.documento, m.historico, 1 FROM movimento_financeiro m WHERE "
        "m.u_delete IS NULL AND m.id_primeira_parcela = " + nova + " ORDER BY 8, 3, 2");
    for (auto& linha : dados.linhas) {
        const Decimal valor = LerDecimal(linha[3]);
        linha[2] = DataNaTela(linha[2]);
        linha[3] = Dinheiro(valor.Sinal() < 0 ? -valor : valor);
        linha[4] = DataNaTela(linha[4]);
        linha.resize(7);
    }
    dados.colunas = { { "situacao", false, "Conta" }, { "id", true, L"Código" }, { "vencimento", false, "Vencimento" }, { "valor", true, "Valor" },
        { "pagamento", false, "Baixa" }, { "documento", false, "Documento" }, { "historico", false, L"Histórico" } };
    return dados;
}

void ClassRemanejamento::Desfazer(const wxString& primeira)
{
    const wxString nova = database.Escapar(primeira);
    const wxString novas = " FROM movimento_financeiro WHERE u_delete IS NULL AND id_primeira_parcela = " + nova;
    Transacao transacao(database);
    database.Execute("UPDATE movimento_financeiro SET " + SqlEditado() + " WHERE u_delete IS NULL AND id_primeira_parcela = " + nova); // prende os registros
    const DataSet ligadas = database.Execute("SELECT id_antigo FROM movimento_financeiro_remanejado WHERE u_delete IS NULL AND id_novo = " + nova);
    if (ligadas.linhas.empty()) {
        throw ERPException(L"Este remanejamento já foi desfeito.");
    }
    if (!database.Execute("SELECT 1" + novas + " AND data_pagto IS NOT NULL LIMIT 1").linhas.empty()) {
        throw ERPException(L"Uma das contas novas já foi paga ou recebida, no total ou em parte. Estorne antes, no botão Baixas.");
    }
    if (!database.Execute("SELECT 1 FROM movimento_financeiro_remanejado r JOIN movimento_financeiro m ON m.id = r.id_antigo WHERE r.u_delete IS NULL AND "
        "m.id_primeira_parcela = " + nova + " LIMIT 1").linhas.empty()) {
        throw ERPException(L"Uma das contas novas já foi remanejada de novo. Desfaça antes o outro remanejamento.");
    }
    database.Execute("UPDATE movimento_financeiro SET " + SqlExcluido() + " WHERE u_delete IS NULL AND id_primeira_parcela = " + nova);
    database.Execute("UPDATE movimento_financeiro_remanejado SET " + SqlExcluido() + " WHERE u_delete IS NULL AND id_novo = " + nova);
    std::vector<wxString> antigas;
    for (const auto& linha : ligadas.linhas) {
        antigas.push_back(linha[0]);
    }
    database.Execute("UPDATE movimento_financeiro SET u_delete = NULL, ts_delete = NULL, " + SqlEditado() + " WHERE id IN " + Lista(antigas));
    for (const wxString& antiga : antigas) {
        financeiro.JuntarPartes(antiga); // uma parte pode ter sido estornada enquanto isso
    }
    transacao.Confirmar();
}
