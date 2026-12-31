#include "FrameCadastroContaCorrente.h"
#include "FramePesquisaContaCorrente.h"
#include "Util.h"
#include <set>

FrameCadastroContaCorrente::FrameCadastroContaCorrente(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "conta_corrente", database), financeiro(*database)
{
    SetSize(FromDIP(wxSize(700, 620)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroContaCorrente::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaContaCorrente>(this, Database());
}

// Os numeros vao para o banco sem os sinais.
static std::string SoLetrasENumeros(const wxString& texto)
{
    wxString limpo;
    for (const wxUniChar letra : texto) {
        if (wxIsalnum(letra)) {
            limpo += letra;
        }
    }
    return limpo.utf8_string();
}

void FrameCadastroContaCorrente::AoLer(Json& registro)
{
    const ClassFinanceiro::SaldoInicial inicial = financeiro.LerSaldoInicial(TextoDoJson(registro.at("id")));
    registro["saldo_inicial"] = inicial.data.empty() ? Json() : inicial.valor.Json();
    registro["saldo_inicial_data"] = inicial.data.empty() ? Json() : Json(inicial.data.utf8_string());
}

void FrameCadastroContaCorrente::LerSaldoDaTela(const Json& registro)
{
    saldo = {};
    saldo.data = TextoDoJson(registro.at("saldo_inicial_data")).Left(10);
    const bool com_valor = registro.at("saldo_inicial").is_number();
    if (com_valor != !saldo.data.empty()) {
        throw com_valor ? CampoException(L"Informe o dia do saldo inicial.", "/saldo_inicial_data") :
            CampoException(L"Informe o saldo inicial. Se a conta não tinha nada, digite 0.", "/saldo_inicial");
    }
    saldo.valor = Decimal::DoJson(registro.at("saldo_inicial"));
    if (saldo.valor != saldo.valor.Arredondar(2)) {
        throw CampoException(L"O valor pode ter até 2 casas depois da vírgula.", "/saldo_inicial");
    }
    if (saldo.data > wxString(wxDateTime::Today().FormatISODate())) { // em ISO, a ordem do texto e a das datas
        throw CampoException(L"O dia do saldo inicial não pode ser depois de hoje.", "/saldo_inicial_data");
    }
}

void FrameCadastroContaCorrente::AoGravar(const Json& registro)
{
    financeiro.GravarSaldoInicial(TextoDoJson(registro.at("id")), saldo);
}

void FrameCadastroContaCorrente::AntesDeGravar(Json& registro)
{
    LerSaldoDaTela(registro);
    registro["nome"] = TextoDoJson(registro.at("nome")).Strip(wxString::both).utf8_string();
    for (const char* campo : { "agencia", "agencia_digito", "conta", "conta_digito" }) {
        registro[campo] = SoLetrasENumeros(TextoDoJson(registro.at(campo)));
    }
    if (registro.at("limite").is_number() && registro.at("limite").get<double>() < 0) {
        throw CampoException(L"O limite não pode ser negativo.", "/limite");
    }
    ConferirBanco(registro);

    std::set<wxString> empresas;
    for (const Json& item : registro.at("empresas")) {
        const Json& empresa = item.at("empresa");
        if (!empresas.insert(TextoDoJson(empresa.at("id"))).second) {
            throw CampoException(wxString::Format(L"A empresa \"%s\" está mais de uma vez na lista.",
                TextoDoJson(empresa.at("nome"))), "/empresas");
        }
    }
}

void FrameCadastroContaCorrente::ConferirBanco(const Json& registro)
{
    if (TextoDoJson(registro.at("tipo")) != "B") {
        return;
    }
    const wxString banco = TextoDoJson(registro.at("banco").at("id"));
    if (banco.empty()) {
        throw CampoException(L"Informe o banco da conta.", "/banco");
    }
    const wxString agencia = TextoDoJson(registro.at("agencia"));
    const wxString conta = TextoDoJson(registro.at("conta"));
    if (conta.empty()) {
        throw CampoException(L"Informe o número da conta.", "/conta");
    }
    // A mesma conta em dois cadastros dividiria o saldo dela.
    const wxString id = TextoDoJson(registro.at("id"));
    const DataSet dados = Database()->Execute("SELECT nome FROM conta_corrente WHERE u_delete IS NULL AND id_banco = " +
        Database()->Escapar(banco) + " AND COALESCE(agencia, '') = " + Database()->Escapar(agencia) + " AND conta = " +
        Database()->Escapar(conta) + " AND COALESCE(conta_digito, '') = " +
        Database()->Escapar(TextoDoJson(registro.at("conta_digito"))) +
        (id.empty() ? wxString() : " AND id <> " + Database()->Escapar(id)) + " LIMIT 1");
    if (!dados.linhas.empty()) {
        throw CampoException(wxString::Format(L"Esta conta já está cadastrada, com o nome \"%s\".", dados.linhas[0][0]), "/conta");
    }
}

void FrameCadastroContaCorrente::AntesDeRestaurar(const Json& registro)
{
    ConferirBanco(registro);
}
