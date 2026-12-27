#include "ComboFlags.h"
#include "ClassException.h"
#include "Util.h"
#include <wx/checklst.h>
#include <algorithm>
#include <vector>

// Lista que abre embaixo do combo. Um clique em qualquer parte da linha marca.
class ComboFlags::Lista : public wxCheckListBox, public wxComboPopup
{
public:
    explicit Lista(ComboFlags& combo) : combo(combo) {}

    bool Create(wxWindow* parent) override
    {
        wxArrayString textos;
        for (size_t bit = 0; bit < combo.nomes.size(); bit++) {
            if (!combo.nomes[bit].empty()) {
                textos.Add(combo.nomes[bit]);
                bits_da_linha.push_back(static_cast<int>(bit));
            }
        }
        if (!wxCheckListBox::Create(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, textos, wxLB_SINGLE)) {
            return false;
        }
        const auto clicou = [this](wxMouseEvent& event) {
            const int linha = HitTest(event.GetPosition());
            if (linha != wxNOT_FOUND) {
                SetSelection(linha);
                combo.Alternar(bits_da_linha[linha]);
                Mostrar();
            }
        };
        Bind(wxEVT_LEFT_DOWN, clicou);
        Bind(wxEVT_LEFT_DCLICK, clicou); // dois cliques rapidos sao dois cliques
        Bind(wxEVT_CHECKLISTBOX, [this](wxCommandEvent& event) { // barra de espaco
            combo.Alternar(bits_da_linha[event.GetInt()]);
            Mostrar();
        });
        return true;
    }

    wxWindow* GetControl(void) override { return this; }
    wxString GetStringValue(void) const override { return TextoDosBits(combo.bits, combo.nomes); }
    void OnPopup(void) override { Mostrar(); }

    wxSize GetAdjustedSize(int largura, int, int altura_maxima) override
    {
        const wxSize tamanho = GetBestSize();
        const int altura = static_cast<int>(GetCount()) * (GetCharHeight() + FromDIP(4)) + FromDIP(6);
        return wxSize(std::max(largura, tamanho.x), std::min(altura, altura_maxima));
    }

private:
    ComboFlags& combo;
    std::vector<int> bits_da_linha;

    void Mostrar(void)
    {
        for (size_t linha = 0; linha < bits_da_linha.size(); linha++) {
            Check(static_cast<unsigned int>(linha), (combo.bits >> bits_da_linha[linha]) & 1u);
        }
    }
};

ComboFlags::ComboFlags(wxWindow* parent, const Campo& campo, const Json& valor)
    : wxComboCtrl(parent, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxCB_READONLY),
    JSONCtrl(campo, valor), nomes(NomesDasFlags(*campo.no))
{
    if (!LerBits(valor, bits)) {
        throw ERPException(wxString::Format(L"O campo \"%s\" precisa ser um número inteiro de 32 bits.", campo.nome));
    }
    if (this->nomes.size() > 32) {
        this->nomes.resize(32);
    }
    SetPopupControl(new Lista(*this));
    SetBits(bits);
}

void ComboFlags::SetBits(uint32_t bits)
{
    this->bits = bits;
    SetText(TextoDosBits(bits, nomes));
}

void ComboFlags::Alternar(int bit)
{
    SetBits(bits ^ (1u << bit));
    Alterou();
}

ComboFlags::Json ComboFlags::Ler(void) const
{
    const int32_t numero = static_cast<int32_t>(bits); // com sinal, para caber em uma coluna INT
    return Gravado().is_string() ? Json(std::to_string(numero)) : Json(numero);
}

wxString ComboFlags::TextoDaCelula(const Json& valor, const Json& no)
{
    const wxString texto = TextoDoJson(valor);
    uint32_t bits = 0;
    return !texto.empty() && LerBits(valor, bits) ? TextoDosBits(bits, NomesDasFlags(no)) : texto;
}

wxArrayString ComboFlags::NomesDasFlags(const Json& no)
{
    wxArrayString nomes;
    for (const Json& nome : Atributo(no, "flags")) {
        nomes.Add(nome.is_string() ? wxString::FromUTF8(nome.get<std::string>()) : wxString());
    }
    return nomes;
}

bool ComboFlags::LerBits(const Json& valor, uint32_t& bits)
{
    if (valor.is_null() || valor == "") {
        bits = 0;
        return true;
    }
    const Json numero = valor.is_string() ? Json::parse(valor.get<std::string>(), nullptr, false) : valor;
    if (numero.is_number_unsigned() && numero.get<uint64_t>() <= UINT32_MAX) {
        bits = static_cast<uint32_t>(numero.get<uint64_t>());
        return true;
    }
    if (numero.is_number_integer() && !numero.is_number_unsigned() && numero.get<int64_t>() >= INT32_MIN) {
        bits = static_cast<uint32_t>(numero.get<int64_t>());
        return true;
    }
    return false;
}

wxString ComboFlags::TextoDosBits(uint32_t bits, const wxArrayString& nomes)
{
    wxString texto;
    for (size_t bit = 0; bit < 32; bit++) {
        if ((bits >> bit) & 1u) {
            const wxString nome = bit < nomes.size() ? nomes[bit] : wxString();
            texto += (texto.empty() ? "" : ", ") +
                (nome.empty() ? wxString::Format("bit %d", static_cast<int>(bit) + 1) : nome);
        }
    }
    return texto;
}
