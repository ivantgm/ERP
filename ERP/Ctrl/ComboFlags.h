#pragma once

#include "JSONCtrl.h"
#include <wx/combo.h>
#include <cstdint>

// Combo em que se marca mais de uma opcao. O valor e um inteiro de 32 bits, e
// cada nome e um bit, na ordem, a partir do menor. Nome vazio e um bit sem uso.
class ComboFlags : public wxComboCtrl, public JSONCtrl
{
public:
    // Lanca ERPException se o valor nao for um inteiro de 32 bits.
    ComboFlags(wxWindow* parent, const Campo& campo, const Json& valor);

    uint32_t GetBits(void) const { return bits; }
    void SetBits(uint32_t bits); // nao chama ao_alterar
    const wxArrayString& Nomes(void) const { return nomes; }

    wxWindow* Janela(void) override { return this; }
    int Largura(void) const override { return 30; }
    wxString Texto(void) const override { return wxString::Format("%u", bits); }
    bool Vazio(void) const override { return bits == 0; }
    void Limpar(void) override { SetBits(0); }

    // Nomes dos bits ligados, separados por virgula.
    static wxString TextoDosBits(uint32_t bits, const wxArrayString& nomes);
    static wxString TextoDaCelula(const Json& valor, const Json& no);
    static wxArrayString NomesDasFlags(const Json& no); // do campo, na estrutura
    // Aceita o inteiro com ou sem sinal: com o bit 32 ligado, pode vir negativo.
    // Devolve false se o valor nao for um inteiro de 32 bits.
    static bool LerBits(const Json& valor, uint32_t& bits);

protected:
    Json Ler(void) const override;

private:
    class Lista;

    wxArrayString nomes;
    uint32_t bits = 0;

    void Alternar(int bit);
};
