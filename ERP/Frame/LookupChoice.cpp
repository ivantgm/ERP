#include "LookupChoice.h"
#include "CadastrosLookup.h"
#include "Util.h"
#include <algorithm>

LookupChoice::LookupChoice(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& tabela, const wxString& todos, std::function<void(void)> ao_mudar)
    : wxChoice(parent, wxID_ANY, wxDefaultPosition, parent->FromDIP(wxSize(190, -1))), database(database), tabela(tabela), ao_mudar(std::move(ao_mudar))
{
    Append(todos);
    Append("Escolher...");
    SetSelection(0);
    Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
        const size_t indice = GetSelection();
        if (indice < chaves.size()) {
            Mudar(indice);
        }
        else {
            CallAfter([this] { Escolher(); }); // depois que a lista fechar
        }
    });
}

void LookupChoice::Mudar(size_t indice)
{
    const bool mudou = indice != atual;
    atual = indice;
    SetSelection(static_cast<int>(indice));
    SetToolTip(indice == 0 ? wxString() : GetString(static_cast<unsigned int>(indice))); // o nome pode nao caber
    if (mudou) {
        ao_mudar();
    }
}

size_t LookupChoice::Incluir(const wxString& chave, const wxString& nome)
{
    const size_t indice = std::find(chaves.begin(), chaves.end(), chave) - chaves.begin();
    if (indice == chaves.size()) {
        chaves.push_back(chave);
        Insert(nome, static_cast<unsigned int>(indice)); // antes do "Escolher..."
    }
    return indice;
}

void LookupChoice::Selecionar(const wxString& chave)
{
    const size_t indice = std::find(chaves.begin(), chaves.end(), chave) - chaves.begin();
    if (indice < chaves.size()) {
        Mudar(indice);
    }
}

void LookupChoice::Escolher(void)
{
    size_t indice = atual; // se a pessoa desistir
    try {
        const std::unique_ptr<FramePesquisa> pesquisa = ProcurarCadastroLookup(tabela).pesquisa(wxGetTopLevelParent(this), database);
        if (pesquisa->ShowModal() == wxID_OK) {
            indice = Incluir(pesquisa->Chave(), TextoDoJson(pesquisa->LerEscolhido().at("nome")));
        }
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), L"Atenção", wxOK | wxICON_INFORMATION, this);
    }
    Mudar(indice);
}
