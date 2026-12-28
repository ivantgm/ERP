#include "FrameEmail.h"
#include <wx/filename.h>

FrameEmail::FrameEmail(wxWindow* parent, const ClassEmail::Mensagem& mensagem, const Acao& enviar)
    : FrameBasico(parent, wxID_ANY, "Enviar e-mail", wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER), anexos(mensagem.anexos),
    enviar(enviar)
{
    wxFlexGridSizer* campos = new wxFlexGridSizer(2, 8, 8);
    campos->AddGrowableCol(1);
    campos->AddGrowableRow(2);
    const auto por = [&](const wxString& rotulo, wxWindow* campo) {
        campos->Add(new wxStaticText(this, wxID_ANY, rotulo), 0, wxTOP, FromDIP(4));
        campos->Add(campo, 1, wxEXPAND);
    };
    // Cada nome antes do campo dele, na ordem em que sao criados: e assim que o leitor de tela sabe qual e.
    m_txtPara = new wxTextCtrl(this, wxID_ANY, mensagem.para, wxDefaultPosition, FromDIP(wxSize(640, -1)));
    m_txtPara->SetToolTip(L"Um ou mais endereços, separados por vírgula ou ponto e vírgula.");
    por("Para", m_txtPara);
    m_txtAssunto = new wxTextCtrl(this, wxID_ANY, mensagem.assunto);
    por("Assunto", m_txtAssunto);
    m_txtTexto = new wxTextCtrl(this, wxID_ANY, mensagem.texto, wxDefaultPosition, FromDIP(wxSize(640, 240)), wxTE_MULTILINE);
    por("Mensagem", m_txtTexto);
    wxArrayString nomes;
    for (const ClassEmail::Anexo& anexo : anexos) {
        nomes.push_back(wxString::Format("%s (%s)", anexo.nome, wxFileName::GetHumanReadableSize(wxULongLong(0, static_cast<unsigned long>(anexo.conteudo.size())),
            "vazio", 1, wxSIZE_CONV_TRADITIONAL)));
    }
    m_anexos = new wxCheckListBox(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(640, 100)), nomes);
    for (unsigned int i = 0; i < m_anexos->GetCount(); i++) {
        m_anexos->Check(i);
    }
    por("Anexos", m_anexos);

    wxButton* botao = new wxButton(this, wxID_OK, "&Enviar");
    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->AddStretchSpacer();
    botoes->Add(botao, 0, wxRIGHT, 8);
    botoes->Add(new wxButton(this, wxID_CANCEL, "&Cancelar"));
    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(campos, 1, wxEXPAND | wxALL, 12);
    principal->Add(botoes, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 12);
    SetSizerAndFit(principal);
    CentreOnParent();
    botao->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Enviar(); });
    m_txtPara->SetFocus();
}

void FrameEmail::Enviar(void)
{
    ClassEmail::Mensagem mensagem{ m_txtPara->GetValue().Strip(wxString::both), m_txtAssunto->GetValue(), m_txtTexto->GetValue(), {} };
    for (size_t i = 0; i < anexos.size(); i++) {
        if (m_anexos->IsChecked(static_cast<unsigned int>(i))) {
            mensagem.anexos.push_back(anexos[i]);
        }
    }
    try {
        enviar(this, mensagem);
        EndModal(wxID_OK);
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
}
