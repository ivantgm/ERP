#pragma once

#include "JSONCtrl.h"
#include <vector>

// Sim/Nao. Guarda do mesmo jeito que esta nos dados: true, 1, "S" ou "1".
class CheckBoxCtrl : public wxCheckBox, public JSONCtrl
{
public:
    CheckBoxCtrl(wxWindow* parent, const Campo& campo, const Json& valor);

    static bool Aceita(const Json& valor) { return Par(valor) != nullptr; }
    // Desmarcado, do mesmo jeito que em outro valor.
    static Json ValorVazio(const Json& modelo);

    wxWindow* Janela(void) override { return this; }
    int Largura(void) const override { return static_cast<int>(Nome().length()) + 3; }
    bool ComRotulo(void) const override { return false; }
    wxString Texto(void) const override { return GetValue() ? "1" : "0"; }
    bool Vazio(void) const override { return false; }
    void Limpar(void) override { SetValue(false); }
    void Preencher(const Json& valor) override { SetValue(valor == true || valor == (*par)[1]); }

protected:
    Json Ler(void) const override { return (*par)[GetValue() ? 1 : 0]; }

private:
    const std::vector<Json>* par; // desmarcado e marcado

    static const std::vector<Json>* Par(const Json& valor); // nullptr se o valor nao for um Sim/Nao
};
