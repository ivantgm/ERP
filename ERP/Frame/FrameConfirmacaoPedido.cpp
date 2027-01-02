#include "FrameConfirmacaoPedido.h"
#include "Util.h"
#include <algorithm>

using Json = ClassControlePedido::Json;

FrameConfirmacaoPedido::FrameConfirmacaoPedido(wxWindow* parent, ClassDatabase& database, const Json& pedido)
    : FrameBasico(parent, wxID_ANY, L"Confirmação do fornecedor", wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE), controle(database), pedido(pedido)
{
    wxFlexGridSizer* campos = new wxFlexGridSizer(2, 10, 10);
    const auto por = [&](const wxString& rotulo, wxWindow* campo) {
        campos->Add(new wxStaticText(this, wxID_ANY, rotulo), 0, wxALIGN_CENTRE_VERTICAL);
        campos->Add(campo);
    };
    const Json& envio = pedido.at("envio");
    m_txtData = new DateTextCtrl(this);
    const wxDateTime antes = DateTextCtrl::DataDoJson(TextoDoJson(envio.at("data_confirmacao")));
    m_txtData->SetData(antes.IsValid() ? antes : wxDateTime::Today());
    por("Respondeu em", m_txtData);
    m_txtNumero = new wxTextCtrl(this, wxID_ANY, TextoDoJson(envio.at("numero_fornecedor")), wxDefaultPosition, FromDIP(wxSize(260, -1)));
    m_txtNumero->SetMaxLength(60);
    por(L"Número do pedido no fornecedor", m_txtNumero);
    m_txtEntrega = new DateTextCtrl(this);
    m_txtEntrega->SetData(DateTextCtrl::DataDoJson(TextoDoJson(pedido.at("data_entrega"))));
    por("Entrega do pedido", m_txtEntrega);

    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(campos, 0, wxALL, 12);
    const Json& itens = pedido.at("itens");
    if (std::any_of(itens.begin(), itens.end(), [](const Json& item) { return !TextoDoJson(item.at("data_entrega")).empty(); })) {
        wxStaticText* aviso = new wxStaticText(this, wxID_ANY, L"Há itens com entrega própria, que não mudam aqui. Para mudar a deles, use Editar.");
        aviso->Wrap(FromDIP(460));
        principal->Add(aviso, 0, wxLEFT | wxRIGHT | wxBOTTOM, 12);
    }
    wxButton* gravar = new wxButton(this, wxID_OK, "&Gravar");
    gravar->SetDefault();
    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->AddStretchSpacer();
    botoes->Add(gravar, 0, wxRIGHT, 8);
    botoes->Add(new wxButton(this, wxID_CANCEL, "&Cancelar"));
    principal->Add(botoes, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 12);
    SetSizerAndFit(principal);
    CentreOnParent();
    gravar->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Confirmar(); });
    m_txtData->SetFocus();
}

void FrameConfirmacaoPedido::Confirmar(void)
{
    try {
        const auto iso = [](const DateTextCtrl* campo) {
            const wxDateTime data = campo->Data();
            return data.IsValid() ? data.FormatISODate() : wxString();
        };
        controle.Confirmar(pedido, { iso(m_txtData), m_txtNumero->GetValue().Strip(wxString::both), iso(m_txtEntrega) });
        EndModal(wxID_OK);
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
}
