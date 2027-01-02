#include "ClassConsultaFinanceira.h"
#include "ClassAdiantamento.h"
#include "ClassException.h"
#include "ClassFinanceiro.h"
#include "ClassRecebimentoPedido.h"
#include "DateTextCtrl.h"
#include "Util.h"
#include <wx/tokenzr.h>
#include <algorithm>
#include <functional>
#include <map>
#include <set>

static wxString Hoje(void)
{
    return wxDateTime::Today().FormatISODate();
}

static Decimal LerDecimal(const wxString& texto)
{
    Decimal valor;
    Decimal::Ler(texto, valor); // vazio e zero
    return valor.Arredondar(2);
}

wxString ClassConsultaFinanceira::DaEmpresa(const wxString& empresa) const
{
    return empresa.empty() ? wxString() : " AND m.id_empresa = " + database.Escapar(empresa);
}

wxString ClassConsultaFinanceira::NoPeriodo(const wxString& coluna, const wxString& de, const wxString& ate) const
{
    return (de.empty() ? wxString() : " AND " + coluna + " >= " + database.Escapar(de)) +
        (ate.empty() ? wxString() : " AND " + coluna + " <= " + database.Escapar(ate));
}

// ---- Fluxo de caixa previsto

wxString ClassConsultaFinanceira::SqlPrevistos(const wxString& empresa) const
{
    return "SELECT m.id AS id, m.valor AS valor, COALESCE(m.data_pagto, m.data_prevista, m.data_vencimento) AS data FROM movimento_financeiro m "
        "LEFT JOIN carteira_cobranca k ON k.id = m.id_carteira WHERE m.u_delete IS NULL AND COALESCE(k.compoe_caixa, 1) = 1 AND "
        "((m.data_pagto IS NULL AND m.tipo IN ('P', 'R')) OR (m.id_conta_corrente IS NOT NULL AND m.data_pagto > " + database.Escapar(Hoje()) + " AND m.tipo NOT IN ('T', 'I')))" +
        DaEmpresa(empresa);
}

wxString ClassConsultaFinanceira::SqlDoPrevisto(const wxString& empresa, const Previsto& previsto) const
{
    return "SELECT f.id AS id, f.valor AS valor FROM (" + SqlPrevistos(empresa) + ") f WHERE 1 = 1" + NoPeriodo("f.data", previsto.de, previsto.ate);
}

ClassConsultaFinanceira::Fluxo ClassConsultaFinanceira::Prever(const wxString& empresa, const wxString& ate, Agrupar agrupar, bool vencidas, const std::vector<DoPedido>& pedidos) const
{
    const wxString hoje = Hoje();
    if (ate.empty()) {
        throw ERPException(L"Informe até que dia o fluxo de caixa vai ser previsto.");
    }
    if (ate < hoje) { // em ISO, a ordem do texto e a das datas
        throw ERPException(L"O fluxo de caixa previsto começa hoje. Escolha um dia de hoje em diante.");
    }
    Fluxo fluxo;
    fluxo.hoje = LerDecimal(database.Execute("SELECT ROUND(COALESCE(SUM(m.valor), 0), 2) FROM movimento_financeiro m LEFT JOIN carteira_cobranca k "
        "ON k.id = m.id_carteira WHERE m.u_delete IS NULL AND COALESCE(k.compoe_caixa, 1) = 1 AND m.id_conta_corrente IS NOT NULL AND m.data_pagto <= " +
        database.Escapar(hoje) + DaEmpresa(empresa)).linhas[0][0]);
    Decimal saldo = fluxo.hoje;
    if (saldo.Sinal() < 0) {
        fluxo.negativo = hoje;
    }
    struct Soma { Decimal entradas, saidas, pedidos; };
    std::map<wxString, Soma> dias;
    for (const auto& linha : database.Execute("SELECT f.data, ROUND(SUM(CASE WHEN f.valor > 0 THEN f.valor ELSE 0 END), 2), "
        "ROUND(SUM(CASE WHEN f.valor < 0 THEN f.valor ELSE 0 END), 2) FROM (" + SqlPrevistos(empresa) + ") f WHERE f.data <= " + database.Escapar(ate) +
        " GROUP BY f.data ORDER BY f.data").linhas) {
        Soma& soma = dias[linha[0].Left(10)];
        soma.entradas += LerDecimal(linha[1]);
        soma.saidas += LerDecimal(linha[2]);
    }
    for (const DoPedido& pedido : pedidos) {
        if (pedido.data.empty()) {
            fluxo.sem_data += pedido.valor;
        }
        else if (!(pedido.data > ate)) {
            dias[pedido.data].pedidos += -pedido.valor;
        }
    }
    for (const auto& somado : dias) {
        const wxString dia = somado.first;
        const bool vencida = dia < hoje;
        if (vencida && !vencidas) {
            continue;
        }
        if (fluxo.periodos.empty() || fluxo.periodos.back().vencidas != vencida || dia > fluxo.periodos.back().ate) {
            Previsto novo;
            novo.vencidas = vencida;
            const wxDateTime data = DateTextCtrl::DataDoJson(dia);
            if (vencida) {
                novo.ate = (wxDateTime::Today() - wxDateSpan::Day()).FormatISODate();
            }
            else if (agrupar == Agrupar::Dia) {
                novo.de = novo.ate = dia;
            }
            else {
                // A semana vai de segunda a domingo. O primeiro e o ultimo periodo podem ficar pela metade.
                const int da_semana = data.GetWeekDay() == wxDateTime::Sun ? 6 : data.GetWeekDay() - 1;
                const wxDateTime de = agrupar == Agrupar::Semana ? data - wxDateSpan::Days(da_semana) : wxDateTime(1, data.GetMonth(), data.GetYear());
                novo.de = de.FormatISODate();
                novo.ate = (agrupar == Agrupar::Semana ? de + wxDateSpan::Days(6) : de.GetLastMonthDay()).FormatISODate();
                novo.de = novo.de < hoje ? hoje : novo.de;
                novo.ate = novo.ate > ate ? ate : novo.ate;
            }
            fluxo.periodos.push_back(novo);
        }
        Previsto& periodo = fluxo.periodos.back();
        const Decimal entradas = somado.second.entradas, saidas = somado.second.saidas, previstos = somado.second.pedidos;
        periodo.entradas += entradas;
        periodo.saidas += saidas;
        periodo.pedidos += previstos;
        fluxo.entradas += entradas;
        fluxo.saidas += saidas;
        fluxo.pedidos += previstos;
        saldo += entradas + saidas + previstos;
        periodo.saldo = saldo;
        // As vencidas contam todas hoje: o saldo no meio delas nao quer dizer nada.
        if (!vencida && fluxo.negativo.empty() && saldo.Sinal() < 0) {
            fluxo.negativo = dia;
        }
    }
    if (!fluxo.periodos.empty() && fluxo.periodos[0].vencidas && fluxo.periodos[0].saldo.Sinal() < 0) {
        fluxo.negativo = hoje;
    }
    fluxo.final = saldo;
    return fluxo;
}

std::vector<ClassConsultaFinanceira::DoPedido> ClassConsultaFinanceira::PedidosPrevistos(const wxString& empresa) const
{
    std::map<wxString, std::vector<ClassRecebimentoPedido::Pendente>> pendentes; // pelo pedido
    for (const ClassRecebimentoPedido::Pendente& pendente : ClassRecebimentoPedido(database).Pendentes(wxEmptyString, wxEmptyString)) {
        if (empresa.empty() || pendente.item.empresa == empresa) {
            pendentes[pendente.item.pedido].push_back(pendente);
        }
    }
    const wxString hoje = Hoje();
    ClassCadastro cadastro("pedido_compra", database);
    const ClassFinanceiro financeiro(database);
    const ClassAdiantamento adiantamento(database);
    std::vector<DoPedido> previstos;
    for (const auto& do_pedido : pendentes) {
        const ClassPedidoCompra::Json pedido = ClassPedidoCompra::Vigente(cadastro.Ler(do_pedido.first));
        std::map<wxString, Decimal> entregas;
        for (const auto& item : pedido.at("itens")) {
            const wxString id = TextoDoJson(item.at("id"));
            const Decimal total = ClassPedidoCompra::TotalDoItem(item);
            Decimal quantidade, somado; // arredonda no acumulado, para a soma das entregas ser a parte que falta
            for (const ClassRecebimentoPedido::Pendente& pendente : do_pedido.second) {
                const Decimal vale = pendente.item.pedida - pendente.item.cancelada;
                if (pendente.item.id != id || vale.Sinal() <= 0) {
                    continue;
                }
                quantidade += pendente.falta;
                const Decimal ate_aqui = (total * quantidade / vale).Arredondar(2);
                entregas[pendente.data.empty() || pendente.data > hoje ? pendente.data : hoje] += ate_aqui - somado;
                somado = ate_aqui;
            }
        }
        const wxString condicao = TextoDoJson(pedido.at("financeiro").at("condicao_pagamento").at("id"));
        std::map<wxString, Decimal> dias;
        for (const auto& entrega : entregas) {
            if (entrega.second.Sinal() <= 0) {
                continue;
            }
            std::vector<ClassParcelas::Parcela> parcelas{ { entrega.first, entrega.second } };
            if (!condicao.empty() && !entrega.first.empty()) {
                const ClassParcelas::Condicao prazos = ClassParcelas::Ler(database, condicao);
                if (!(entrega.second * Decimal(100) < Decimal(static_cast<int>(prazos.prazos.size())))) { // um centavo para cada, ao menos
                    parcelas = ClassParcelas::Gerar(entrega.second, entrega.first, prazos);
                }
            }
            for (const ClassParcelas::Parcela& parcela : parcelas) {
                dias[parcela.vencimento.empty() ? wxString() : financeiro.ProximoDiaUtil(parcela.vencimento)] += parcela.valor;
            }
        }
        const ClassAdiantamento::Saldo saldo = adiantamento.Ler(do_pedido.first);
        Decimal adiantado = saldo.aberto + saldo.Disponivel();
        const auto incluir = [&](const wxString& data, Decimal valor) {
            const Decimal coberto = adiantado < valor ? adiantado : valor;
            adiantado = adiantado - coberto;
            valor = valor - coberto;
            if (valor.Sinal() > 0) {
                previstos.push_back({ do_pedido.first, do_pedido.second[0].fornecedor, data, valor });
            }
        };
        for (const auto& dia : dias) {
            if (!dia.first.empty()) {
                incluir(dia.first, dia.second);
            }
        }
        if (dias.count(wxEmptyString)) { // por ultimo
            incluir(wxEmptyString, dias[wxEmptyString]);
        }
    }
    std::stable_sort(previstos.begin(), previstos.end(), [](const DoPedido& um, const DoPedido& outro) { return um.data < outro.data; });
    return previstos;
}

// ---- Posicao por pessoa

wxString ClassConsultaFinanceira::SqlDaPosicao(const wxString& empresa, const wxString& de, const wxString& ate, Mostrar mostrar) const
{
    const wxString em_dia = database.Escapar(ClassFinanceiro(database).VencimentoEmDia());
    const wxString pago = "m.data_pagto IS NOT NULL" + NoPeriodo("m.data_pagto", de, ate);
    const auto soma = [](const wxString& condicao, const char* sinal, const wxString& nome) {
        return ", ROUND(SUM(CASE WHEN " + condicao + " THEN " + sinal + "m.valor ELSE 0 END), 2) AS " + nome;
    };
    // Os juros, o desconto e a tarifa seguem a conta deles, e o avulso, o sinal.
    static const wxString RECEBER = "(COALESCE(o.tipo, m.tipo) = 'R' OR (m.tipo = 'A' AND m.valor > 0))";
    static const wxString PAGAR = "(COALESCE(o.tipo, m.tipo) = 'P' OR (m.tipo = 'A' AND m.valor < 0))";
    const wxString posicao = "SELECT m.id_pessoa AS id" +
        soma("m.data_pagto IS NULL AND m.tipo = 'R' AND m.data_vencimento < " + em_dia, "", "receber_vencido") +
        soma("m.data_pagto IS NULL AND m.tipo = 'R' AND m.data_vencimento >= " + em_dia, "", "receber") +
        soma("m.data_pagto IS NULL AND m.tipo = 'P' AND m.data_vencimento < " + em_dia, "-", "pagar_vencido") +
        soma("m.data_pagto IS NULL AND m.tipo = 'P' AND m.data_vencimento >= " + em_dia, "-", "pagar") +
        soma("m.data_pagto IS NULL AND m.tipo IN ('P', 'R')", "", "aberto") +
        soma(pago + " AND " + RECEBER, "", "recebido") + soma(pago + " AND " + PAGAR, "-", "pago") +
        " FROM movimento_financeiro m LEFT JOIN movimento_financeiro o ON o.id = m.id_titulo WHERE m.u_delete IS NULL AND m.id_pessoa IS NOT NULL AND "
        "m.tipo NOT IN ('T', 'I') AND (m.data_pagto IS NULL OR (" + pago + "))" + DaEmpresa(empresa) + " GROUP BY m.id_pessoa";
    static const wxString VENCIDAS = "q.receber_vencido <> 0 OR q.pagar_vencido <> 0";
    return "SELECT q.id AS id, p.nome AS nome, q.receber_vencido AS receber_vencido, q.receber AS receber, q.pagar_vencido AS pagar_vencido, "
        "q.pagar AS pagar, q.aberto AS aberto, q.recebido AS recebido, q.pago AS pago FROM (" + posicao + ") q LEFT JOIN pessoa p ON p.id = q.id" +
        (mostrar == Mostrar::Todas ? wxString() : " WHERE " + VENCIDAS + (mostrar == Mostrar::Vencidas ? "" : " OR q.receber <> 0 OR q.pagar <> 0"));
}

wxString ClassConsultaFinanceira::SqlDaPessoa(const wxString& pessoa, const wxString& empresa, const wxString& de, const wxString& ate) const
{
    return "SELECT m.id AS id, m.valor AS valor FROM movimento_financeiro m WHERE m.u_delete IS NULL AND m.tipo NOT IN ('T', 'I') AND m.id_pessoa = " +
        database.Escapar(pessoa) + " AND (m.data_pagto IS NULL OR (1 = 1" + NoPeriodo("m.data_pagto", de, ate) + "))" + DaEmpresa(empresa);
}

// ---- Resultado por plano de contas

wxString ClassConsultaFinanceira::SqlRateados(const Filtro& filtro) const
{
    // No rateio, o que esta vazio e o do lancamento. No SQLite, o resultado do COALESCE nao e igual a um id entre aspas.
    return "SELECT m.id AS id, COALESCE(r.id_plano_contas, m.id_plano_contas) AS plano, m.valor * COALESCE(r.percentual, 100) / 100 AS valor "
        "FROM movimento_financeiro m LEFT JOIN movimento_financeiro_rateio r ON r.id_movimento_financeiro = m.id AND r.u_delete IS NULL "
        "WHERE m.u_delete IS NULL AND m.tipo NOT IN ('T', 'I') AND " + (filtro.emissao ? wxString("1 = 1") : wxString("m.data_pagto IS NOT NULL")) +
        NoPeriodo(filtro.emissao ? "m.data_emissao" : "m.data_pagto", filtro.de, filtro.ate) + DaEmpresa(filtro.empresa) +
        (filtro.centro.empty() ? wxString() : " AND COALESCE(r.id_centro_custo, m.id_centro_custo) = " + filtro.centro);
}

wxString ClassConsultaFinanceira::SqlDaConta(const Filtro& filtro, const Conta& conta) const
{
    wxString planos;
    for (const wxString& plano : conta.planos) {
        planos += (planos.empty() ? "" : ", ") + plano;
    }
    return "SELECT b.id AS id, SUM(b.valor) AS valor FROM (" + SqlRateados(filtro) + ") b WHERE " + (!planos.empty() ? "b.plano IN (" + planos + ")" :
        wxString("b.plano IS NULL AND b.valor ") + (conta.valor.Sinal() < 0 ? "< 0" : "> 0")) + " GROUP BY b.id";
}

ClassConsultaFinanceira::Resultado ClassConsultaFinanceira::Calcular(const Filtro& filtro) const
{
    if (!filtro.de.empty() && !filtro.ate.empty() && filtro.de > filtro.ate) {
        throw ERPException(L"O começo do período é depois do fim.");
    }
    std::map<wxString, Decimal> valores; // de cada conta do plano, sem as de baixo
    Conta sem_plano[2]; // o que entrou e o que saiu
    for (const auto& linha : database.Execute("SELECT b.plano, CASE WHEN b.valor < 0 THEN 1 ELSE 0 END AS saida, ROUND(SUM(b.valor), 2) FROM (" +
        SqlRateados(filtro) + ") b GROUP BY b.plano, CASE WHEN b.valor < 0 THEN 1 ELSE 0 END").linhas) {
        if (linha[0].empty()) {
            sem_plano[linha[1] == "1"].valor += LerDecimal(linha[2]);
        }
        else {
            valores[linha[0]] += LerDecimal(linha[2]);
        }
    }

    // As excluidas tambem: os lancamentos delas continuam.
    struct Plano { wxString id, codigo, nome; bool resultado; };
    std::map<wxString, std::vector<Plano>> abaixo; // pela conta acima; o tamanho antes do codigo deixa a 10 depois da 9
    for (const auto& linha : database.Execute("SELECT id, id_pai, codigo, nome, resultado FROM plano_contas ORDER BY LENGTH(codigo), codigo, id").linhas) {
        abaixo[linha[1]].push_back({ linha[0], linha[2], linha[3], linha[4] == "1" });
    }
    Resultado resultado;
    // Devolve se a conta, ou uma de baixo, tem algum lancamento.
    const std::function<bool(const Plano&, int)> incluir = [&](const Plano& plano, int nivel) {
        const auto proprio = valores.find(plano.id);
        bool tem = proprio != valores.end();
        const size_t posicao = resultado.contas.size();
        Conta conta;
        conta.codigo = plano.codigo;
        conta.nome = plano.nome;
        conta.nivel = nivel;
        conta.valor = tem ? proprio->second : Decimal();
        conta.planos = { plano.id };
        resultado.contas.push_back(conta);
        for (const Plano& filha : abaixo[plano.id]) {
            const size_t dela = resultado.contas.size();
            if (incluir(filha, nivel + 1)) {
                tem = true;
                const Conta& somada = resultado.contas[dela];
                conta.valor += somada.valor;
                conta.planos.insert(conta.planos.end(), somada.planos.begin(), somada.planos.end());
            }
        }
        if (tem) {
            resultado.contas[posicao] = conta;
        }
        else {
            resultado.contas.resize(posicao);
        }
        return tem;
    };
    const std::vector<Plano> raizes = abaixo[wxEmptyString];
    for (const Plano& raiz : raizes) {
        if (raiz.resultado || !filtro.resultado) {
            incluir(raiz, 1);
        }
    }
    for (int saida = 0; saida < 2; saida++) {
        if (sem_plano[saida].valor.Sinal() != 0) {
            sem_plano[saida].nome = saida ? L"Saídas sem plano de contas" : L"Entradas sem plano de contas";
            resultado.contas.push_back(sem_plano[saida]);
        }
    }
    for (const Conta& conta : resultado.contas) {
        if (conta.nivel == 1) {
            (conta.valor.Sinal() < 0 ? resultado.despesas : resultado.receitas) += conta.valor;
        }
    }
    if (resultado.receitas.Sinal() > 0) {
        for (Conta& conta : resultado.contas) {
            conta.tem_percentual = true;
            conta.percentual = (conta.valor * Decimal(100) / resultado.receitas).Arredondar(2);
        }
    }
    return resultado;
}

// ---- Para as telas

wxString ClassConsultaFinanceira::SqlProcurar(ClassDatabase& database, const wxString& texto, const std::vector<wxString>& colunas)
{
    wxString filtro;
    for (const wxString& palavra : wxStringTokenize(SemAcentos(texto))) {
        wxString condicao;
        for (const wxString& coluna : colunas) {
            const wxString procurada = coluna.StartsWith("data") ? DateTextCtrl::TextoParaBusca(palavra) : palavra;
            condicao += (condicao.empty() ? "" : " OR ") + database.SqlSemAcentos("r." + coluna) + " LIKE " +
                database.Escapar("%" + EscaparLike(procurada) + "%") + " ESCAPE '!'";
        }
        try {
            condicao += " OR ROUND(ABS(r.valor), 2) = " + ClassFinanceiro::LerValor(palavra).Texto(2);
        }
        catch (const ERPException&) {
            // Nao e um valor.
        }
        filtro += (filtro.empty() ? " WHERE (" : " AND (") + condicao + ")";
    }
    return filtro;
}
