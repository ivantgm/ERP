#pragma once

#include "JSONCtrl.h"
#include <vector>

// Lista aberta: escolhe uma das opcoes ou digita outro texto.
class ComboBoxCtrl : public wxComboBox, public JSONCtrl
{
public:
    ComboBoxCtrl(wxWindow* parent, const Campo& campo, const Json& valor);

    wxWindow* Janela(void) override { return this; }
    int Largura(void) const override { return maior + 5; }
    // O valor da opcao, se o texto for o caption dela, ou o proprio texto. Com captions
    // repetidos, vale a opcao escolhida na lista.
    wxString Texto(void) const override;
    void Limpar(void) override { ChangeValue(wxEmptyString); }
    void Focar(void) override
    {
        SetFocus();
        SelectAll();
    }
    void Conferir(void) const override { ConferirTamanho(Texto()); }

protected:
    Json Ler(void) const override { return Texto().empty() ? SemValor() : ComoNosDados(Texto()); }

private:
    std::vector<wxString> valores; // de cada opcao
    int maior;                     // tamanho da maior
};
