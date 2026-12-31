#include "FrameCadastroTitulo.h"
#include "ClassUsuario.h"
#include "FrameBaixa.h"
#include "FrameBaixasConta.h"
#include "FrameParcelas.h"
#include "Util.h"
#include <set>

static wxString Texto(const FrameCadastro::Json& registro, const char* campo)
{
    return TextoDoJson(registro.at(FrameCadastro::Json::json_pointer(campo))).Strip(wxString::both);
}

FrameCadastroTitulo::FrameCadastroTitulo(wxWindow* parent, const wxString& layout, const char* tipo, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, layout, database), financeiro(*database), tipo(tipo)
{
    m_btnBaixar = AdicionarBotao(Pagar() ? "&Pagar..." : "&Receber...", wxART_TICK_MARK, [this] { Baixar(); });
    if (!ClassUsuario(*database).Pode(Pagar() ? "pagar_contas" : "receber_contas")) {
        m_btnBaixar->Hide();
    }
    AdicionarBotao("&Baixas...", wxART_LIST_VIEW, [this] { MostrarBaixas(); });
    SetSize(FromDIP(wxSize(960, 700)));
    CentreOnParent();
}

void FrameCadastroTitulo::TrocarSinal(Json& registro) const
{
    if (Pagar() && registro.at("valor").is_number()) {
        registro["valor"] = (-Decimal::DoJson(registro.at("valor"))).Json();
    }
}

void FrameCadastroTitulo::AoLer(Json& registro)
{
    if (registro.at("tipo") != tipo) { // a tabela tem outros
        throw ERPException(Pagar() ? L"Este registro não é uma conta a pagar." : L"Este registro não é uma conta a receber.");
    }
    TrocarSinal(registro);
}

void FrameCadastroTitulo::AoIniciar(Json& registro)
{
    const DataSet dados = Database()->Execute("SELECT id_pessoa FROM empresa WHERE u_delete IS NULL LIMIT 2");
    if (dados.linhas.size() == 1) { // com uma so, nao ha o que escolher
        Cadastro().PorColuna(registro, { "id_empresa", dados.linhas[0][0] });
    }
}

void FrameCadastroTitulo::AntesDeEditar(const Json& registro)
{
    financeiro.ConferirEmAberto(Texto(registro, "/id"));
}

void FrameCadastroTitulo::AoMudarModo(void)
{
    if (GetModo() == Modo::Edicao) {
        Formulario()->Bloquear(Json::json_pointer("/parcelas"));
    }
    if (GetModo() == Modo::Consulta && TemRegistro() && !Texto(Registro(), "/data_pagto").empty()) {
        m_btnBaixar->Disable();
    }
}

void FrameCadastroTitulo::Baixar(void)
{
    if (FrameBaixa(this, Database(), Pagar(), { Texto(Registro(), "/id") }).ShowModal() == wxID_OK) {
        Recarregar();
    }
}

void FrameCadastroTitulo::MostrarBaixas(void)
{
    const wxString id = Texto(Registro(), "/id");
    FrameBaixasConta frame(this, Database(), Pagar(), id);
    frame.ShowModal();
    if (frame.Estornou()) {
        Abrir(financeiro.Vigente(id));
    }
}

bool FrameCadastroTitulo::Mudou(const Json& registro, const char* campo) const
{
    return GetModo() != Modo::Edicao || Texto(registro, campo) != Texto(Registro(), campo);
}

void FrameCadastroTitulo::AntesDeGravar(Json& registro)
{
    parcelas.clear();
    if (GetModo() == Modo::Edicao) {
        financeiro.ConferirEmAberto(Texto(registro, "/id")); // pode ter sido paga enquanto isso
    }
    for (const char* campo : { "documento", "historico" }) {
        registro[campo] = TextoDoJson(registro.at(campo)).Strip(wxString::both).utf8_string();
    }
    for (const char* campo : { "/data_vencimento", "/data_emissao", "/valor", "/empresa/id", "/pessoa/id" }) {
        if (Texto(registro, campo).empty()) {
            return; // quem avisa e o campo requerido
        }
    }
    const Decimal valor = Decimal::DoJson(registro.at("valor"));
    if (valor.Sinal() <= 0) {
        throw CampoException(L"O valor precisa ser maior que zero.", "/valor");
    }
    if (valor != valor.Arredondar(2)) {
        throw CampoException(L"O valor pode ter até 2 casas depois da vírgula.", "/valor");
    }
    if (Texto(registro, "/data_vencimento") < Texto(registro, "/data_emissao")) { // em ISO, a ordem do texto e a das datas
        throw CampoException(L"O vencimento não pode ser antes da emissão.", "/data_vencimento");
    }
    ConferirClassificacao(registro);
    ConferirRateio(registro);
    registro["data_prevista"] = financeiro.ProximoDiaUtil(Texto(registro, "/data_vencimento")).utf8_string();
    if (GetModo() == Modo::Novo) {
        Parcelar(registro);
    }
    TrocarSinal(registro);
}

// O que ja estava gravado continua, mesmo que o cadastro dele tenha mudado.
void FrameCadastroTitulo::ConferirClassificacao(const Json& registro) const
{
    if (Mudou(registro, "/conta_corrente/id") || Mudou(registro, "/empresa/id")) {
        financeiro.ConferirConta(Texto(registro, "/conta_corrente/id"), Texto(registro, "/empresa/id"), "/conta_corrente");
    }
    if (Mudou(registro, "/plano_contas/id")) {
        financeiro.ConferirPlano(Texto(registro, "/plano_contas/id"), "/plano_contas");
    }
}

void FrameCadastroTitulo::ConferirRateio(const Json& registro) const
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

// Com mais de uma parcela, este registro passa a ser a primeira. AoGravar() inclui as outras.
void FrameCadastroTitulo::Parcelar(Json& registro)
{
    long quantidade = 1;
    const wxString digitado = Texto(registro, "/parcelas");
    if (!digitado.empty() && (!digitado.ToLong(&quantidade) || quantidade < 1 || quantidade > ClassFinanceiro::MAXIMO_PARCELAS)) {
        throw CampoException(wxString::Format(L"O número de parcelas precisa ser de 1 a %d.", +ClassFinanceiro::MAXIMO_PARCELAS), "/parcelas");
    }
    registro["parcelas"] = quantidade;
    registro["parcela"] = 1;
    if (quantidade == 1) {
        return;
    }
    FrameParcelas frame(this, Decimal::DoJson(registro.at("valor")), Texto(registro, "/data_vencimento"), static_cast<int>(quantidade));
    if (frame.ShowModal() != wxID_OK) {
        throw AcaoCanceladaException();
    }
    parcelas = frame.Parcelas();
    if (parcelas[0].vencimento < Texto(registro, "/data_emissao")) {
        throw CampoException(L"O vencimento não pode ser antes da emissão.", "/data_vencimento");
    }
    registro["valor"] = parcelas[0].valor.Json();
    registro["data_vencimento"] = parcelas[0].vencimento.utf8_string();
    registro["data_prevista"] = financeiro.ProximoDiaUtil(parcelas[0].vencimento).utf8_string();
}

void FrameCadastroTitulo::AoGravar(const Json& registro)
{
    if (GetModo() != Modo::Novo || parcelas.empty()) {
        return;
    }
    if (Pagar()) {
        for (ClassFinanceiro::Parcela& parcela : parcelas) {
            parcela.valor = -parcela.valor;
        }
    }
    financeiro.IncluirParcelas(Texto(registro, "/id"), parcelas);
}

void FrameCadastroTitulo::AntesDeExcluir(const Json& registro)
{
    excluir_outras = 0;
    const wxString id = Texto(registro, "/id");
    financeiro.ConferirEmAberto(id);
    const int outras = financeiro.OutrasEmAberto(id);
    if (outras == 0) {
        return;
    }
    wxMessageDialog pergunta(this, wxString::Format(L"Esta é a parcela %s de %s, e há mais %d em aberto. O que você quer excluir?",
        Texto(registro, "/parcela"), Texto(registro, "/parcelas"), outras), "Excluir", wxYES_NO | wxCANCEL | wxICON_QUESTION);
    pergunta.SetYesNoCancelLabels(L"&Só esta", "&Todas em aberto", "&Cancelar");
    const int resposta = pergunta.ShowModal();
    if (resposta == wxID_CANCEL) {
        throw AcaoCanceladaException();
    }
    excluir_outras = resposta == wxID_NO ? outras : 0;
}

wxString FrameCadastroTitulo::PerguntaExcluir(const Json& registro) const
{
    return excluir_outras == 0 ? FrameCadastro::PerguntaExcluir(registro) :
        wxString::Format(L"Deseja excluir as %d parcelas em aberto?", excluir_outras + 1);
}

void FrameCadastroTitulo::AoExcluir(const Json& registro)
{
    const wxString id = Texto(registro, "/id");
    financeiro.ConferirEmAberto(id); // pode ter sido paga enquanto a pergunta estava na tela
    if (excluir_outras > 0) {
        financeiro.ExcluirOutrasEmAberto(id);
    }
}
