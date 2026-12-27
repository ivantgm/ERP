#pragma once

#include "ClassMascara.h"
#include "JSONCtrl.h"

// Texto de uma linha, como nome e descricao. Aplica a mascara, a caixa (upper, lower) e os
// tamanhos da estrutura. O valor sai sem os sinais da mascara, a nao ser que os dados ja
// viessem com eles. E a base dos outros campos em que se digita.
class TextCtrl : public wxTextCtrl, public JSONCtrl
{
public:
    using JSONCtrl::Campo;

    TextCtrl(wxWindow* parent, const Campo& campo, const Json& valor);
    // Um texto dentro de outro controle, sem ser um campo.
    explicit TextCtrl(wxWindow* parent, long estilo = 0);

    wxWindow* Janela(void) override { return this; }
    int Largura(void) const override;
    wxString Texto(void) const override { return GetValue(); }
    void Preencher(const Json& valor) override;
    void Limpar(void) override { ChangeValue(wxEmptyString); }
    void Focar(void) override;
    void SetTextoVazio(const wxString& texto) override { SetHint(texto); }
    void Conferir(void) const override;
    // Bloqueado, o texto ainda pode ser copiado.
    void PermitirEdicao(bool permitir) override { SetEditable(permitir); }

protected:
    TextCtrl(wxWindow* parent, const Campo& campo, const Json& valor, const wxString& texto, long estilo,
        const wxSize& tamanho = wxDefaultSize);

    const ClassMascara& Mascara(void) const { return mascara; }
    virtual wxString TextoDoTamanho(void) const; // o que conta para tamanho_minimo e tamanho_maximo
    Json Ler(void) const override;
    void Formatar(void) override;

private:
    const ClassMascara mascara;
    wxString caixa;

    int Maximo(void) const; // de caracteres; 0 = sem limite
    void OnTexto(wxCommandEvent& event);
};
