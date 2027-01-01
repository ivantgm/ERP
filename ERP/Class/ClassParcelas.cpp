#include "ClassParcelas.h"
#include "ClassException.h"
#include "Util.h"
#include <wx/crt.h>
#include <wx/datetime.h>
#include <wx/math.h>
#include <algorithm>

static wxDateTime LerData(const wxString& texto)
{
    wxDateTime data;
    if (!data.ParseISODate(texto.Left(10))) {
        throw ERPException(wxString::Format(L"A data \"%s\" não é válida.", texto));
    }
    return data;
}

static Decimal Truncar(const Decimal& valor)
{
    const Decimal arredondado = valor.Arredondar(2);
    return arredondado > valor ? arredondado - Decimal(1) / Decimal(100) : arredondado;
}

// "sobra" como em Condicao.
static std::vector<Decimal> DividirValor(const Decimal& valor, const std::vector<Decimal>& percentuais, bool iguais, const wxString& sobra)
{
    const Decimal centavo = Decimal(1) / Decimal(100);
    const int quantidade = static_cast<int>(percentuais.size());
    if (quantidade < 1 || valor < centavo * Decimal(quantidade)) {
        throw ERPException(L"O valor é pequeno demais para tantas parcelas.");
    }
    const Decimal exata = valor / Decimal(quantidade);
    Decimal parte = sobra == "U" ? exata.Arredondar(2) : Truncar(exata);
    if ((valor - parte * Decimal(quantidade - 1)).Sinal() <= 0) { // o arredondamento comeria a ultima
        parte = parte - centavo;
    }
    std::vector<Decimal> valores;
    Decimal resto = valor;
    for (const Decimal& percentual : percentuais) {
        const Decimal do_percentual = valor * percentual / Decimal(100);
        valores.push_back(iguais ? parte : sobra == "D" ? Truncar(do_percentual) : do_percentual.Arredondar(2));
        resto = resto - valores.back();
    }
    if (sobra == "D") { // truncados, sobra menos de um centavo por parcela
        for (size_t i = 0; i < valores.size() && resto.Sinal() > 0; i++) {
            valores[i] += centavo;
            resto = resto - centavo;
        }
    }
    else {
        Decimal& com_sobra = sobra == "P" ? valores.front() : valores.back();
        com_sobra += resto;
    }
    if (std::any_of(valores.begin(), valores.end(), [](const Decimal& um) { return um.Sinal() <= 0; })) {
        throw ERPException(L"O valor é pequeno demais para tantas parcelas.");
    }
    return valores;
}

static wxDateTime Vencimento(const wxDateTime& anterior, const wxString& contagem, int dias)
{
    wxDateTime dia = anterior;
    if (contagem == "S") {
        do { // ate a segunda-feira seguinte
            dia += wxDateSpan::Day();
        } while (dia.GetWeekDay() != wxDateTime::Mon);
        while (dia.GetWeekDay() + 1 != dias) {
            dia += wxDateSpan::Day();
        }
        return dia;
    }
    if (contagem == "Q" && dia.GetDay() <= 15) {
        dia.SetDay(15);
    }
    else if (contagem == "M" || contagem == "Q") {
        dia.SetToLastMonthDay(dia.GetMonth(), dia.GetYear());
    }
    return dia + wxDateSpan::Days(dias);
}

ClassParcelas::Condicao ClassParcelas::Ler(ClassDatabase& database, const wxString& id)
{
    const DataSet dados = database.Execute("SELECT nome, tipo, contagem, sobra, ativo FROM condicao_pagamento WHERE id = " + database.Escapar(id));
    if (dados.linhas.empty()) {
        throw ERPException(L"A condição de pagamento não foi encontrada.");
    }
    const std::vector<wxString>& linha = dados.linhas[0];
    Condicao condicao = { linha[0], linha[1], linha[2], linha[3], linha[4] == "1", {} };
    for (const auto& parcela : database.Execute("SELECT dias, percentual FROM condicao_pagamento_parcela WHERE u_delete IS NULL AND "
            "id_condicao_pagamento = " + database.Escapar(id) + " ORDER BY posicao, id").linhas) {
        Condicao::Prazo prazo;
        prazo.dias = wxAtoi(parcela[0]);
        Decimal::Ler(parcela[1], prazo.percentual); // vazio fica zero
        condicao.prazos.push_back(prazo);
    }
    return condicao;
}

ClassParcelas::Condicao ClassParcelas::DoRegistro(const Json& registro)
{
    Condicao condicao = { TextoDoJson(registro.at("nome")), TextoDoJson(registro.at("tipo")), TextoDoJson(registro.at("contagem")),
        TextoDoJson(registro.at("sobra")), registro.at("ativo") == true, {} };
    for (const Json& parcela : registro.at("parcelas")) {
        condicao.prazos.push_back({ wxAtoi(TextoDoJson(parcela.at("dias"))), Decimal::DoJson(parcela.at("percentual")) });
    }
    return condicao;
}

void ClassParcelas::Conferir(const Condicao& condicao)
{
    const size_t quantidade = condicao.prazos.size();
    if (quantidade < 1 || quantidade > static_cast<size_t>(MAXIMO)) {
        throw CampoException(quantidade ? wxString::Format(L"A condição pode ter até %d parcelas.", +MAXIMO) :
            wxString(L"Inclua ao menos uma parcela. À vista é uma parcela com 0 dias."), "/parcelas");
    }
    const bool semana = condicao.contagem == "S";
    size_t com_percentual = 0;
    Decimal soma;
    for (size_t i = 0; i < quantidade; i++) {
        const Condicao::Prazo& prazo = condicao.prazos[i];
        if (semana && (prazo.dias < 1 || prazo.dias > 7)) {
            throw CampoException(wxString::Format(L"Fora a semana, os dias da parcela %zu são o dia da semana em que ela vence: 1 domingo, "
                L"2 segunda, 3 terça, 4 quarta, 5 quinta, 6 sexta ou 7 sábado.", i + 1), "/parcelas");
        }
        if (prazo.dias < 0 || prazo.dias > MAXIMO_DIAS) {
            throw CampoException(wxString::Format(L"Os dias da parcela %zu precisam ser de 0 a %d.", i + 1, +MAXIMO_DIAS), "/parcelas");
        }
        if (prazo.percentual.Sinal() < 0) {
            throw CampoException(wxString::Format(L"O percentual da parcela %zu não pode ser menor que zero.", i + 1), "/parcelas");
        }
        com_percentual += prazo.percentual.Sinal() > 0;
        soma += prazo.percentual;
    }
    if (com_percentual == 0) {
        return;
    }
    if (com_percentual < quantidade) {
        throw CampoException(L"Preencha o percentual de todas as parcelas ou, para dividir em partes iguais, de nenhuma.", "/parcelas");
    }
    if (soma != Decimal(100)) {
        throw CampoException(wxString::Format(L"Os percentuais somam %s%%, e precisam somar 100%%.", FormatarNumero(soma.Texto(2), 2)), "/parcelas");
    }
}

std::vector<ClassParcelas::Parcela> ClassParcelas::Gerar(const Decimal& valor, const wxString& base, const Condicao& condicao)
{
    Conferir(condicao);
    std::vector<Decimal> percentuais;
    for (const Condicao::Prazo& prazo : condicao.prazos) {
        percentuais.push_back(prazo.percentual);
    }
    const std::vector<Decimal> valores = DividirValor(valor, percentuais, percentuais[0].Sinal() == 0, condicao.sobra);
    wxDateTime dia = LerData(base);
    std::vector<Parcela> parcelas;
    for (size_t i = 0; i < valores.size(); i++) {
        dia = Vencimento(dia, condicao.contagem, condicao.prazos[i].dias);
        parcelas.push_back({ dia.FormatISODate(), valores[i] });
    }
    return parcelas;
}

std::vector<ClassParcelas::Parcela> ClassParcelas::Dividir(const Decimal& valor, const wxString& vencimento, int quantidade, int dias)
{
    const std::vector<Decimal> valores = DividirValor(valor, std::vector<Decimal>(std::max(quantidade, 0)), true, "U");
    const wxDateTime primeiro = LerData(vencimento);
    std::vector<Parcela> parcelas;
    for (int i = 0; i < quantidade; i++) {
        // Sempre a partir do primeiro: dia 31, 28 e 31 de novo.
        const wxDateTime dia = primeiro + (dias > 0 ? wxDateSpan::Days(dias * i) : wxDateSpan::Months(i));
        parcelas.push_back({ dia.FormatISODate(), valores[i] });
    }
    return parcelas;
}

int ClassParcelas::DiasEntre(const wxString& de, const wxString& ate)
{
    return wxRound((LerData(ate) - LerData(de)).GetMinutes() / (24 * 60.0)); // o dia do horario de verao tem 23 ou 25 horas
}

Decimal ClassParcelas::PrazoMedio(const std::vector<Parcela>& parcelas, const wxString& base)
{
    Decimal total, soma;
    for (const Parcela& parcela : parcelas) {
        total += parcela.valor;
        soma += parcela.valor * Decimal(DiasEntre(base, parcela.vencimento));
    }
    return total.Sinal() ? soma / total : Decimal();
}
