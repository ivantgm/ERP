#include "FrameBaixarTitulos.h"
#include "ClassUsuario.h"
#include "FrameBaixa.h"
#include "FrameBaixasConta.h"
#include "FrameRemanejamento.h"
#include "FrameRemanejar.h"

FrameBaixarTitulos::FrameBaixarTitulos(wxWindow* parent, const wxString& layout, const char* tipo, std::shared_ptr<ClassDatabase> database)
    : FramePesquisaTitulo(parent, layout, tipo, database), pagar(wxString(tipo) == "P")
{
    SetTitle(pagar ? "Pagar contas" : "Receber contas");
    SetRotuloEscolher(pagar ? "Pa&gar..." : "&Receber...");
    FindWindow(wxID_CANCEL)->SetLabel("&Fechar");
    Tabela()->AdicionarBotao("&Baixas...", wxART_LIST_VIEW, [this] { MostrarBaixas(); }, Grid::Painel::EmCima);
    wxButton* remanejar = Tabela()->AdicionarBotao("Re&manejar...", wxART_REDO, [this] { Remanejar(); }, Grid::Painel::EmCima);
    if (!ClassUsuario(*database).Pode("remanejar_contas")) {
        remanejar->Disable();
        remanejar->SetToolTip(L"Seu usuário não tem a permissão para remanejar contas.");
    }
    Tabela()->AdicionarBotao("Ver remane&jamento...", wxART_LIST_VIEW, [this] { MostrarRemanejamento(); }, Grid::Painel::EmCima);
    // Um dialogo aberto sem ShowModal() so se esconderia.
    Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Close(); }, wxID_CANCEL);
    Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent&) { Destroy(); });
    Preparar();
}

std::vector<wxString> FrameBaixarTitulos::Escolhidas(void) const
{
    std::vector<wxString> ids;
    for (const int linha : Tabela()->LinhasEscolhidas()) {
        ids.push_back(Tabela()->GetCellValue(linha, 0));
    }
    return ids;
}

wxString FrameBaixarTitulos::DoCursor(void) const
{
    if (LinhaAtual() < 0) {
        throw ERPException(L"Escolha antes uma conta na tabela.");
    }
    return Tabela()->GetCellValue(LinhaAtual(), 0);
}

void FrameBaixarTitulos::Remanejar(void)
{
    if (FrameRemanejar(this, Database(), Escolhidas()).ShowModal() == wxID_OK) {
        Atualizar();
    }
}

void FrameBaixarTitulos::MostrarRemanejamento(void)
{
    FrameRemanejamento frame(this, Database(), DoCursor());
    frame.ShowModal();
    if (frame.Desfez()) {
        Atualizar();
    }
}

void FrameBaixarTitulos::Escolher(void)
{
    const std::vector<wxString> ids = Escolhidas();
    if (ids.empty()) {
        return;
    }
    try {
        if (FrameBaixa(this, Database(), pagar, ids).ShowModal() == wxID_OK) {
            Atualizar();
        }
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
}

void FrameBaixarTitulos::MostrarBaixas(void)
{
    FrameBaixasConta frame(this, Database(), pagar, DoCursor());
    frame.ShowModal();
    if (frame.Estornou()) {
        Atualizar();
    }
}
