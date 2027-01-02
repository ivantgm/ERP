#pragma once

#include "ClassDatabase.h"
#include <wx/wx.h>
#include <functional>
#include <memory>
#include <vector>

// Filtro por um registro de outra tabela, com a pesquisa dela: todos, os que ja foram escolhidos ou "Escolher...", que poe
// mais um na lista. A tabela precisa ter as telas em CadastrosLookup e o campo "nome" no cadastro dela.
class LookupChoice : public wxChoice
{
public:
    // "ao_mudar" e chamada quando a escolha muda.
    LookupChoice(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& tabela, const wxString& todos, std::function<void(void)> ao_mudar);

    const wxString& Chave(void) const { return chaves[atual]; } // vazia = todos
    // Poe um na lista sem ser pelo "Escolher...", e sem escolher, se ele ainda nao estiver. Devolve o indice dele.
    size_t Incluir(const wxString& chave, const wxString& nome);
    void Selecionar(const wxString& chave); // um que ja esta na lista, ou vazia

private:
    std::shared_ptr<ClassDatabase> database;
    const wxString tabela;
    std::vector<wxString> chaves = { wxString() }; // na ordem da lista, sem o "Escolher..."
    size_t atual = 0;
    std::function<void(void)> ao_mudar;

    void Escolher(void);
    void Mudar(size_t indice); // avisa, se for outro
};
