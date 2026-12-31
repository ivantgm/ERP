#include "ClassOFX.h"
#include "ClassException.h"
#include "Util.h"
#include "Vigencia.h"
#include <wx/datetime.h>
#include <map>

using Campos = std::map<wxString, wxString>;

static wxString SemEntidades(wxString texto)
{
    static const std::pair<const char*, const char*> ENTIDADES[] = { { "&lt;", "<" }, { "&gt;", ">" }, { "&quot;", "\"" }, { "&apos;", "'" },
        { "&nbsp;", " " }, { "&amp;", "&" } }; // o & por ultimo
    for (const auto& entidade : ENTIDADES) {
        texto.Replace(entidade.first, entidade.second);
    }
    return texto;
}

// "20261231120000[-3:BRT]" vira "2026-12-31". Vazia se nao for uma data.
static wxString LerData(const wxString& texto)
{
    wxDateTime data;
    wxString::const_iterator fim;
    const wxString dia = texto.Left(8);
    return SoNumeros(dia) && dia.length() == 8 && data.ParseFormat(dia, "%Y%m%d", &fim) ? data.FormatISODate() : wxString();
}

// O padrao manda usar o ponto, mas ha bancos que mandam "-1.234,56".
static bool LerValor(wxString texto, Decimal& valor)
{
    texto.Replace(" ", wxEmptyString);
    texto.Replace("+", wxEmptyString);
    const size_t virgula = texto.rfind(','), ponto = texto.rfind('.');
    if (virgula != wxString::npos && ponto != wxString::npos) {
        texto.Replace(virgula > ponto ? "." : ",", wxEmptyString);
    }
    return Decimal::Ler(texto, valor);
}

static ExtratoOFX::Linha LerLinha(Campos& campos)
{
    ExtratoOFX::Linha linha;
    linha.data = LerData(campos["DTPOSTED"]);
    if (linha.data.empty() || !LerValor(campos["TRNAMT"], linha.valor)) {
        throw ERPException(wxString::Format(L"O arquivo tem uma linha com a data \"%s\" e o valor \"%s\", que não dá para ler.",
            campos["DTPOSTED"], campos["TRNAMT"]));
    }
    linha.valor = linha.valor.Arredondar(2);
    const wxString nome = campos["NAME"], memo = campos["MEMO"];
    linha.historico = nome.empty() || memo.Contains(nome) ? memo : memo.empty() || nome.Contains(memo) ? nome : nome + " " + memo;
    linha.documento = campos["CHECKNUM"].empty() ? campos["REFNUM"] : campos["CHECKNUM"];
    linha.codigo = campos["FITID"];
    return linha;
}

std::vector<ExtratoOFX> LerOFX(const std::string& conteudo)
{
    const size_t inicio = conteudo.find("<OFX>");
    if (inicio == std::string::npos) {
        throw ERPException(L"Este arquivo não é um OFX. No site do banco, escolha o formato OFX ao baixar o extrato. Em alguns, ele se chama Money.");
    }
    std::vector<ExtratoOFX> extratos;
    Campos campos; // da linha ou do saldo que esta sendo lido
    enum { FORA, LINHA, SALDO } onde = FORA;
    const auto terminar = [&] {
        if (onde == LINHA) {
            const ExtratoOFX::Linha linha = LerLinha(campos);
            if (linha.valor.Sinal() != 0) {
                extratos.back().linhas.push_back(linha);
            }
        }
        else if (onde == SALDO && LerValor(campos["BALAMT"], extratos.back().saldo)) {
            extratos.back().data_saldo = LerData(campos["DTASOF"]);
        }
        campos.clear();
        onde = FORA;
    };
    for (size_t abre = inicio; abre != std::string::npos;) {
        const size_t fecha = conteudo.find('>', abre);
        if (fecha == std::string::npos) {
            break;
        }
        const wxString marca = TextoDoBanco(conteudo.data() + abre + 1, fecha - abre - 1).Strip(wxString::both).Upper();
        abre = conteudo.find('<', fecha);
        const size_t tamanho = (abre == std::string::npos ? conteudo.size() : abre) - fecha - 1;
        const wxString valor = SemEntidades(TextoDoBanco(conteudo.data() + fecha + 1, tamanho)).Strip(wxString::both);
        if (marca == "STMTRS" || marca == "CCSTMTRS") {
            extratos.emplace_back();
        }
        else if (extratos.empty()) {
            continue;
        }
        else if (marca == "STMTTRN" || marca == "LEDGERBAL") {
            terminar();
            onde = marca == "STMTTRN" ? LINHA : SALDO;
        }
        else if (marca == "/STMTTRN" || marca == "/LEDGERBAL" || marca == "/BANKTRANLIST" || marca == "AVAILBAL" || marca == "/STMTRS" || marca == "/CCSTMTRS") {
            terminar();
        }
        else if (onde != FORA) {
            campos.insert({ marca, valor }); // vale o primeiro: ha outro NAME dentro do PAYEE
        }
        else if (marca == "BANKID" || marca == "BRANCHID" || marca == "ACCTID") {
            wxString& campo = marca == "BANKID" ? extratos.back().banco : marca == "BRANCHID" ? extratos.back().agencia : extratos.back().conta;
            campo = campo.empty() ? valor : campo;
        }
    }
    if (extratos.empty()) {
        throw ERPException(L"Este arquivo OFX não tem o extrato de nenhuma conta.");
    }
    return extratos;
}
