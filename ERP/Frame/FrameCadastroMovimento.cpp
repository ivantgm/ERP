#include "FrameCadastroMovimento.h"
#include "Util.h"
#include <set>

FrameCadastroMovimento::FrameCadastroMovimento(wxWindow* parent, const wxString& layout, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, layout, database), financeiro(*database)
{
}

wxString FrameCadastroMovimento::Texto(const Json& registro, const char* campo)
{
    return TextoDoJson(registro.at(Json::json_pointer(campo))).Strip(wxString::both);
}

void FrameCadastroMovimento::AoIniciar(Json& registro)
{
    const DataSet dados = Database()->Execute("SELECT id_pessoa FROM empresa WHERE u_delete IS NULL LIMIT 2");
    if (dados.linhas.size() == 1) { // com uma so, nao ha o que escolher
        Cadastro().PorColuna(registro, { "id_empresa", dados.linhas[0][0] });
    }
    if (!linha_banco) {
        return;
    }
    const bool saida = linha_banco->valor.Sinal() < 0, transferencia = registro.contains("conta_destino");
    registro["data_pagto"] = linha_banco->data.utf8_string();
    registro["valor"] = (saida ? -linha_banco->valor : linha_banco->valor).Json();
    registro["historico"] = linha_banco->historico.utf8_string();
    registro["documento"] = linha_banco->documento.utf8_string();
    std::vector<ClassCadastro::Filtrado> campos = { { "id_empresa", ClassConciliacao(*Database()).EmpresaDaConta(linha_banco->conta) },
        { transferencia && !saida ? "id_conta_destino" : "id_conta_corrente", linha_banco->conta } };
    if (!transferencia) {
        registro["operacao"] = saida ? "S" : "E";
        campos.insert(campos.end(), { { "id_plano_contas", linha_banco->plano }, { "id_centro_custo", linha_banco->centro },
            { "id_forma_pagamento", linha_banco->forma } });
    }
    for (const ClassCadastro::Filtrado& campo : campos) {
        if (!campo.valor.empty()) {
            Cadastro().PorColuna(registro, campo);
        }
    }
}

void FrameCadastroMovimento::ConciliarComALinha(const Json& registro)
{
    if (!linha_banco) {
        return;
    }
    wxString id = Texto(registro, "/id");
    if (linha_banco->valor.Sinal() > 0 && registro.contains("conta_destino")) { // o que entrou na conta e a outra ponta
        id = Database()->Execute("SELECT id FROM movimento_financeiro WHERE u_delete IS NULL AND id_transferencia = " + id).linhas.at(0)[0];
    }
    ClassConciliacao(*Database()).Ligar(linha_banco->id, { id });
}

bool FrameCadastroMovimento::Mudou(const Json& registro, const char* campo) const
{
    return GetModo() != Modo::Edicao || Texto(registro, campo) != Texto(Registro(), campo);
}

void FrameCadastroMovimento::AcertarTextos(Json& registro)
{
    for (const char* campo : { "documento", "historico" }) {
        registro[campo] = TextoDoJson(registro.at(campo)).Strip(wxString::both).utf8_string();
    }
}

void FrameCadastroMovimento::ConferirValor(const Json& registro)
{
    const Decimal valor = Decimal::DoJson(registro.at("valor"));
    if (valor.Sinal() <= 0) {
        throw CampoException(L"O valor precisa ser maior que zero.", "/valor");
    }
    if (valor != valor.Arredondar(2)) {
        throw CampoException(L"O valor pode ter até 2 casas depois da vírgula.", "/valor");
    }
}

void FrameCadastroMovimento::ConfirmarDataFutura(const Json& registro)
{
    if (Mudou(registro, "/data_pagto") && Texto(registro, "/data_pagto") > wxString(wxDateTime::Today().FormatISODate()) &&
        wxMessageBox(L"A data ainda não chegou.\n\nDeseja gravar assim mesmo?", L"Confirmação", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) {
        throw AcaoCanceladaException();
    }
}

// O que ja estava gravado continua, mesmo que o cadastro dele tenha mudado.
void FrameCadastroMovimento::ConferirClassificacao(const Json& registro) const
{
    if (Mudou(registro, "/conta_corrente/id") || Mudou(registro, "/empresa/id")) {
        financeiro.ConferirConta(Texto(registro, "/conta_corrente/id"), Texto(registro, "/empresa/id"), "/conta_corrente");
    }
    if (Mudou(registro, "/plano_contas/id")) {
        financeiro.ConferirPlano(Texto(registro, "/plano_contas/id"), "/plano_contas");
    }
}

void FrameCadastroMovimento::ConferirRateio(const Json& registro) const
{
    const Json& rateio = registro.at("rateio");
    if (rateio.empty()) {
        return;
    }
    std::set<wxString> antigos; // planos que ja estavam
    if (GetModo() == Modo::Edicao) {
        for (const Json& item : Registro().at("rateio")) {
            antigos.insert(Texto(item, "/plano_contas/id"));
        }
    }
    Decimal soma;
    std::set<std::pair<wxString, wxString>> usados;
    for (const Json& item : rateio) {
        const wxString plano = Texto(item, "/plano_contas/id"), centro = Texto(item, "/centro_custo/id");
        if (plano.empty() && centro.empty()) {
            throw CampoException(L"No rateio, cada linha precisa de um plano de contas, de um centro de custo ou dos dois.", "/rateio");
        }
        if (!usados.insert({ plano, centro }).second) {
            throw CampoException(L"No rateio, há duas linhas com o mesmo plano de contas e o mesmo centro de custo. Junte as duas.", "/rateio");
        }
        const Decimal percentual = Decimal::DoJson(item.at("percentual"));
        if (percentual.Sinal() <= 0) {
            throw CampoException(L"No rateio, o percentual de cada linha precisa ser maior que zero.", "/rateio");
        }
        soma += percentual;
        if (antigos.count(plano) == 0) {
            financeiro.ConferirPlano(plano, "/rateio");
        }
    }
    if (soma != Decimal(100)) {
        throw CampoException(wxString::Format(L"A soma do rateio é %s%%, e tem de ser 100%%.", FormatarNumero(soma.Texto(0), 0)), "/rateio");
    }
}
