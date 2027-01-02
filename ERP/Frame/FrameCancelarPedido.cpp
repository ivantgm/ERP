#include "FrameCancelarPedido.h"
#include "ClassRecebimentoPedido.h"
#include "Util.h"

FrameCancelarPedido::FrameCancelarPedido(wxWindow* parent, ClassDatabase& database, const ClassControlePedido::Json& pedido)
    : FrameBasico(parent, wxID_ANY, "Cancelar o pedido de compra " + TextoDoJson(pedido.at("id")), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
    controle(database), pedido(pedido), itens(controle.Cancelaveis(pedido))
{
    ClassControlePedido::Json completo = pedido;
    ClassRecebimentoPedido(database).CompletarPedido(completo);

    wxArrayString nomes;
    for (const size_t indice : itens) {
        const ClassControlePedido::Json& item = completo.at("itens").at(indice);
        nomes.Add(wxString::Format("%s - %s (%s %s)", TextoDoJson(item.at("posicao")), TextoDoJson(item.at("descricao")), FormatarNumero(TextoDoJson(item.at("quantidade_falta")), 0),
            TextoDoJson(item.at("unidade"))));
    }
    for (const ClassControlePedido::Json& item : completo.at("itens")) {
        recebeu = recebeu || !item.at("quantidade_recebida").is_null();
    }
    wxStaticText* explica = new wxStaticText(this, wxID_ANY, L"Marque o que não vai mais chegar:");
    m_lstItens = new wxCheckListBox(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(620, 200)), nomes);
    wxButton* todos = new wxButton(this, wxID_ANY, "Marcar &todos");
    wxButton* nenhum = new wxButton(this, wxID_ANY, "&Desmarcar todos");
    m_lblResumo = new wxStaticText(this, wxID_ANY, wxEmptyString);
    m_lblResumo->SetFont(m_lblResumo->GetFont().Bold());
    wxStaticText* motivo = new wxStaticText(this, wxID_ANY, L"Motivo, que fica só no ERP:");
    m_txtMotivo = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, FromDIP(wxSize(620, 70)), wxTE_MULTILINE);
    wxButton* confirmar = new wxButton(this, wxID_OK, "&Cancelar o que marquei");
    wxButton* voltar = new wxButton(this, wxID_CANCEL, "&Voltar");

    wxBoxSizer* marcar = new wxBoxSizer(wxHORIZONTAL);
    marcar->Add(m_lblResumo, 1, wxALIGN_CENTRE_VERTICAL);
    marcar->Add(todos, 0, wxRIGHT, 8);
    marcar->Add(nenhum);
    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->AddStretchSpacer();
    botoes->Add(confirmar, 0, wxRIGHT, 8);
    botoes->Add(voltar);
    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(explica, 0, wxLEFT | wxRIGHT | wxTOP, 12);
    principal->Add(m_lstItens, 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 12);
    principal->Add(marcar, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 12);
    principal->Add(motivo, 0, wxLEFT | wxRIGHT | wxTOP, 12);
    principal->Add(m_txtMotivo, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 12);
    principal->Add(botoes, 0, wxEXPAND | wxALL, 12);
    SetSizer(principal);
    Marcar(true);
    principal->SetSizeHints(this);
    CentreOnParent();

    m_lstItens->Bind(wxEVT_CHECKLISTBOX, [this](wxCommandEvent&) { Resumir(); });
    todos->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Marcar(true); });
    nenhum->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Marcar(false); });
    confirmar->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Confirmar(); });
    m_lstItens->SetFocus();
}

std::vector<size_t> FrameCancelarPedido::Marcados(void) const
{
    std::vector<size_t> marcados;
    for (size_t i = 0; i < itens.size(); i++) {
        if (m_lstItens->IsChecked(static_cast<unsigned int>(i))) {
            marcados.push_back(itens[i]);
        }
    }
    return marcados;
}

void FrameCancelarPedido::Marcar(bool todos)
{
    for (unsigned int i = 0; i < m_lstItens->GetCount(); i++) {
        m_lstItens->Check(i, todos);
    }
    Resumir();
}

void FrameCancelarPedido::Resumir(void)
{
    const size_t quantos = Marcados().size();
    m_lblResumo->SetLabel(quantos == itens.size() ? (recebeu ? wxString("Tudo o que falta vai ser cancelado, e o pedido fica como recebido.") :
        wxString("O pedido inteiro vai ser cancelado.")) : quantos == 0 ? wxString("Nada marcado.") :
        quantos == 1 ? wxString("1 item vai ser cancelado, e o resto do pedido continua.") :
        wxString::Format(L"%zu itens vão ser cancelados, e o resto do pedido continua.", quantos));
}

void FrameCancelarPedido::Confirmar(void)
{
    try {
        adiantamento = controle.Cancelar(pedido, Marcados(), m_txtMotivo->GetValue());
        EndModal(wxID_OK);
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
}
