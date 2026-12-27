#include "FrameSobre.h"
#include <wx/hyperlink.h>

FrameSobre::FrameSobre(wxWindow* parent) : FrameBasico(parent, wxID_ANY, "Sobre")
{
    wxStaticText* m_lblNome = new wxStaticText(this, wxID_ANY, "MILIOGO:ERP");
    m_lblNome->SetFont(m_lblNome->GetFont().Bold().Scaled(1.6f));

    wxFlexGridSizer* contatos = new wxFlexGridSizer(2, 6, 8);
    contatos->Add(new wxStaticText(this, wxID_ANY, "Site:"));
    contatos->Add(new wxHyperlinkCtrl(this, wxID_ANY, "miliogo.com", "https://miliogo.com"));
    contatos->Add(new wxStaticText(this, wxID_ANY, "E-mail:"));
    contatos->Add(new wxHyperlinkCtrl(this, wxID_ANY, "ivantgm@gmail.com", "mailto:ivantgm@gmail.com"));

    wxButton* m_btnOk = new wxButton(this, wxID_OK, "&OK");
    m_btnOk->SetDefault();
    SetEscapeId(wxID_OK);

    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(m_lblNome, 0, wxLEFT | wxRIGHT | wxTOP, 16);
    principal->Add(new wxStaticText(this, wxID_ANY, L"Este programa é um software open source (código aberto)."),
        0, wxLEFT | wxRIGHT | wxTOP, 16);
    principal->Add(new wxStaticText(this, wxID_ANY,
        L"É distribuído sob a GNU General Public License, versão 3 (GPL 3): você pode usar,\n"
        L"modificar e redistribuir o programa, nos termos dessa licença.\n\n"
        L"O programa é fornecido SEM NENHUMA GARANTIA, nem mesmo a garantia implícita de\n"
        L"comercialização ou de adequação a uma finalidade específica."),
        0, wxLEFT | wxRIGHT | wxTOP, 16);
    principal->Add(new wxHyperlinkCtrl(this, wxID_ANY, L"Ler a licença completa", "https://www.gnu.org/licenses/gpl-3.0.html"),
        0, wxLEFT | wxRIGHT | wxTOP, 16);
    principal->Add(new wxStaticText(this, wxID_ANY, "Para maiores detalhes, acesse o site ou escreva para o e-mail:"),
        0, wxLEFT | wxRIGHT | wxTOP, 16);
    principal->Add(contatos, 0, wxALL, 16);
    principal->Add(m_btnOk, 0, wxALIGN_RIGHT | wxLEFT | wxRIGHT | wxBOTTOM, 16);
    SetSizerAndFit(principal);
    m_btnOk->SetFocus();
    CentreOnParent();
}
