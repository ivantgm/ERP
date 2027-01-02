#include "FrameCadastroTitulo.h"
#include "ClassDevolucaoCompra.h"
#include "ClassEfetivacaoCompra.h"
#include "ClassUsuario.h"
#include "FrameBaixa.h"
#include "FrameBaixasConta.h"
#include "FrameParcelas.h"
#include "FrameRemanejamento.h"

FrameCadastroTitulo::FrameCadastroTitulo(wxWindow* parent, const wxString& layout, const char* tipo, std::shared_ptr<ClassDatabase> database)
    : FrameCadastroMovimento(parent, layout, database), tipo(tipo)
{
    m_btnBaixar = AdicionarBotao(Pagar() ? "&Pagar..." : "&Receber...", wxART_TICK_MARK, [this] { Baixar(); });
    if (!ClassUsuario(*database).Pode(Pagar() ? "pagar_contas" : "receber_contas")) {
        m_btnBaixar->Hide();
    }
    AdicionarBotao("&Baixas...", wxART_LIST_VIEW, [this] { MostrarBaixas(); });
    AdicionarBotao("Remane&jamento...", wxART_REDO, [this] { MostrarRemanejamento(); });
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

void FrameCadastroTitulo::AntesDeEditar(const Json& registro)
{
    financeiro.ConferirEmAberto(Texto(registro, "/id"));
}

void FrameCadastroTitulo::AoMudarModo(void)
{
    if (GetModo() == Modo::Edicao) {
        Formulario()->Bloquear(Json::json_pointer("/parcelas"));
        if (!Texto(Registro(), "/id_compra").empty() || !Texto(Registro(), "/id_devolucao").empty()) { // o vencimento, a forma e a classificacao continuam livres
            for (const char* campo : { "/valor", "/pessoa", "/empresa", "/data_emissao" }) {
                Formulario()->Bloquear(Json::json_pointer(campo));
            }
        }
    }
    if (GetModo() == Modo::Edicao && !Texto(Registro(), "/id_pedido_compra").empty()) { // do adiantamento: a soma e a classificacao dele nao podem mudar
        for (const char* campo : { "/valor", "/pessoa", "/empresa", "/data_emissao", "/plano_contas" }) {
            Formulario()->Bloquear(Json::json_pointer(campo));
        }
        Formulario()->BloquearLista(Json::json_pointer("/rateio"));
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

void FrameCadastroTitulo::MostrarRemanejamento(void)
{
    FrameRemanejamento frame(this, Database(), Texto(Registro(), "/id"));
    frame.ShowModal();
    if (frame.Desfez()) { // a conta da tela foi excluida
        Abrir(frame.Antiga());
    }
}

void FrameCadastroTitulo::AntesDeGravar(Json& registro)
{
    parcelas.clear();
    if (GetModo() == Modo::Edicao) {
        financeiro.ConferirEmAberto(Texto(registro, "/id")); // pode ter sido paga enquanto isso
    }
    AcertarTextos(registro);
    for (const char* campo : { "/data_vencimento", "/data_emissao", "/valor", "/empresa/id", "/pessoa/id" }) {
        if (Texto(registro, campo).empty()) {
            return; // quem avisa e o campo requerido
        }
    }
    ConferirValor(registro);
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

// Com mais de uma parcela, este registro passa a ser a primeira. AoGravar() inclui as outras.
void FrameCadastroTitulo::Parcelar(Json& registro)
{
    long quantidade = 1;
    const wxString digitado = Texto(registro, "/parcelas");
    if (!digitado.empty() && (!digitado.ToLong(&quantidade) || quantidade < 1 || quantidade > ClassParcelas::MAXIMO)) {
        throw CampoException(wxString::Format(L"O número de parcelas precisa ser de 1 a %d.", +ClassParcelas::MAXIMO), "/parcelas");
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
        for (ClassParcelas::Parcela& parcela : parcelas) {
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
    ClassEfetivacaoCompra::RecusarConta(*Database(), id, L"excluí-la");
    ClassDevolucaoCompra::RecusarConta(*Database(), id, L"excluí-la");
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
