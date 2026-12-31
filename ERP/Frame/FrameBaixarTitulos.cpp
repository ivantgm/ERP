#include "FrameBaixarTitulos.h"
#include "FrameBaixa.h"
#include "FrameBaixasConta.h"

FrameBaixarTitulos::FrameBaixarTitulos(wxWindow* parent, const wxString& layout, const char* tipo, std::shared_ptr<ClassDatabase> database)
    : FramePesquisaTitulo(parent, layout, tipo, database), pagar(wxString(tipo) == "P")
{
    SetTitle(pagar ? "Pagar contas" : "Receber contas");
    SetRotuloEscolher(pagar ? "Pa&gar..." : "&Receber...");
    FindWindow(wxID_CANCEL)->SetLabel("&Fechar");
    Tabela()->AdicionarBotao("&Baixas...", wxART_LIST_VIEW, [this] { MostrarBaixas(); }, Grid::Painel::EmCima);
    // Um dialogo aberto sem ShowModal() so se esconderia.
    Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Close(); }, wxID_CANCEL);
    Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent&) { Destroy(); });
    Preparar();
}

void FrameBaixarTitulos::Escolher(void)
{
    std::vector<wxString> ids;
    for (const int linha : Tabela()->LinhasEscolhidas()) {
        ids.push_back(Tabela()->GetCellValue(linha, 0));
    }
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
    if (LinhaAtual() < 0) {
        throw ERPException(L"Escolha antes uma conta na tabela.");
    }
    FrameBaixasConta frame(this, Database(), pagar, Tabela()->GetCellValue(LinhaAtual(), 0));
    frame.ShowModal();
    if (frame.Estornou()) {
        Atualizar();
    }
}
