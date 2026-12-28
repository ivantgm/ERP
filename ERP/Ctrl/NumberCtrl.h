#pragma once

#include "TextCtrl.h"
#include "Util.h"
#include <string>
#include <vector>

// Numero sem tipo na estrutura, e a base do IntegerCtrl e do DoubleCtrl.
//
// Aceita "1.234,56". O numero digitado e guardado com todas as casas: a precisao so vale para
// mostrar e, se ela esconder alguma, a dica traz o valor completo. O formato e aplicado ao sair
// do campo e no Enter; o que nao for um numero fica como foi digitado.
//
// Tem largura fixa (ver JSONCtrl::Estica()).
class NumberCtrl : public TextCtrl
{
public:
    NumberCtrl(wxWindow* parent, const Campo& campo, const Json& valor);

    int Largura(void) const override { return LARGURA_FIXA; }
    bool Estica(void) const override { return false; }
    wxString Texto(void) const override; // com as casas que a precisao esconde
    bool Mudou(void) const override;
    void Preencher(const Json& valor) override;

    // Como o numero aparece na tela, conforme o tipo e a precisao da estrutura.
    static wxString TextoDoNumero(const Json& valor, const Json& no);
    // Soma de um campo em todos os itens, do mesmo jeito.
    static wxString TextoDaSoma(const Json& itens, const std::string& campo, const Json& no);
    // A soma ate cada um dos itens. "ordem" diz quais somar, um depois do outro, e os textos
    // saem na mesma ordem.
    static std::vector<wxString> TextosAcumulados(const Json& itens, const std::vector<int>& ordem, const std::string& campo,
        const Json& no);

protected:
    // ---- O que muda em cada tipo de numero

    virtual bool ComTipo(void) const { return false; } // mostra com TextoDoNumero()
    virtual void ConferirMilhares(const wxString&) const {} // o texto tem pontos que parecem de milhar
    virtual void ConferirNumero(const TextoNumero&) const {}
    virtual Json Converter(const Json& numero) const { return numero; }

    wxString TextoDoTamanho(void) const override;
    Json Ler(void) const override;
    void Formatar(void) override;

private:
    // Do que a pessoa digitou, depois de formatar. Digitar de novo descarta.
    wxString formatado;
    wxString completo;

    TextoNumero LerDigitado(const wxString& digitado) const; // lanca ERPException
    void FormatarDigitado(void);
    bool Formatado(void) const; // a tela tem o que FormatarDigitado() deixou
    void MostrarCompleto(const wxString& numero); // a dica, se a tela esconde alguma casa
};
