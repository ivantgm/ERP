#pragma once

#include "JSONCtrl.h"
#include <vector>

// Lista fechada: so da para escolher uma das opcoes.
class ChoiceCtrl : public wxChoice, public JSONCtrl
{
public:
    ChoiceCtrl(wxWindow* parent, const Campo& campo, const Json& valor);

    // Escolhe a opcao com este valor, sem chamar ao_alterar.
    void Escolher(const Json& valor);

    wxWindow* Janela(void) override { return this; }
    int Largura(void) const override { return maior + 5; }
    wxString Texto(void) const override { return wxString::Format("%d", GetSelection()); }
    bool Vazio(void) const override;
    void Preencher(const Json& valor) override { Escolher(valor); }
    void Limpar(void) override { SetSelection(wxNOT_FOUND); }

protected:
    Json Ler(void) const override { return GetSelection() < 0 ? SemValor() : valores[GetSelection()]; }

private:
    std::vector<Json> valores; // de cada opcao
    int maior = 0;             // tamanho da maior

    void Adicionar(const wxString& caption, const Json& valor);
};
