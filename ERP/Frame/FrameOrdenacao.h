#pragma once

#include "ClassCadastro.h"
#include "FrameBasico.h"
#include <wx/checklst.h>
#include <vector>

// Escolhe os campos que ordenam uma pesquisa, a prioridade e o sentido de cada um.
class FrameOrdenacao : public FrameBasico<wxDialog>
{
public:
    struct Campo
    {
        wxString coluna; // no banco
        wxString titulo;
    };

    // "ordem" e a escolha atual; vazia = ordem padrao.
    FrameOrdenacao(wxWindow* parent, const std::vector<Campo>& campos, const std::vector<OrdemCampo>& ordem);

    std::vector<OrdemCampo> Ordem(void) const;

private:
    struct Item
    {
        Campo campo;
        size_t posicao; // de fabrica, para os que nao estao marcados
        bool usado;
        bool decrescente;
    };
    std::vector<Item> itens; // na ordem da lista: os usados vem primeiro
    wxCheckListBox* m_lista;
    wxChoice* m_choSentido;
    wxButton* m_btnSubir;
    wxButton* m_btnDescer;

    void Mostrar(size_t escolhido);
    void Escolher(size_t item);
    void Usar(size_t item, bool usado);
    void Mover(int passo);
};
