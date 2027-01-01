#pragma once

#include "ClassParcelas.h"
#include "FrameBasico.h"
#include <wx/spinctrl.h>

// Pergunta quantas parcelas uma condicao de pagamento vai ter, para incluir todas de uma vez.
class FrameMontarParcelas : public FrameBasico<wxDialog>
{
public:
    explicit FrameMontarParcelas(wxWindow* parent)
        : FrameBasico(parent, wxID_ANY, "Montar parcelas")
    {
        m_spnQuantidade = new wxSpinCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS, 1, ClassParcelas::MAXIMO, 3);
        m_spnDias = new wxSpinCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS, 0, ClassParcelas::MAXIMO_DIAS, 30);
        m_chkEntrada = new wxCheckBox(this, wxID_ANY, L"A &primeira é a entrada, com 0 dias");
        wxFlexGridSizer* campos = new wxFlexGridSizer(2, FromDIP(wxSize(8, 8)));
        const auto campo = [&](const wxString& rotulo, wxWindow* controle) {
            campos->Add(new wxStaticText(this, wxID_ANY, rotulo), 0, wxALIGN_CENTER_VERTICAL);
            campos->Add(controle);
        };
        campo("&Quantas parcelas:", m_spnQuantidade);
        campo(L"&Dias de uma para a outra:", m_spnDias);
        wxButton* ok = new wxButton(this, wxID_OK, "&Montar");
        ok->SetDefault();
        wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
        botoes->AddStretchSpacer();
        botoes->Add(ok);
        botoes->Add(new wxButton(this, wxID_CANCEL, "&Cancelar"), 0, wxLEFT, 8);
        wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
        principal->Add(campos, 0, wxALL, 10);
        principal->Add(m_chkEntrada, 0, wxLEFT | wxRIGHT, 10);
        principal->Add(botoes, 0, wxEXPAND | wxALL, 10);
        SetSizerAndFit(principal);
        CentreOnParent();
        m_spnQuantidade->SetFocus();
    }

    int Quantidade(void) const { return m_spnQuantidade->GetValue(); }
    int Dias(void) const { return m_spnDias->GetValue(); }
    bool Entrada(void) const { return m_chkEntrada->GetValue(); }

private:
    wxSpinCtrl* m_spnQuantidade;
    wxSpinCtrl* m_spnDias;
    wxCheckBox* m_chkEntrada;
};
