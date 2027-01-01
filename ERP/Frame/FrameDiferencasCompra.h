#pragma once

#include "ClassConferenciaCompra.h"
#include "FrameBasico.h"
#include "Grid.h"
#include <memory>

// O que a contagem de uma compra teve de diferente da nota (ver ClassConferenciaCompra). Quem pode efetivar resolve cada uma, e
// os outros so veem. Uma solucao vale para o produto inteiro, com todos os lotes dele.
//
// Devolve wxID_OK se a compra saiu de conferida, para contar de novo ou para digitacao.
class FrameDiferencasCompra : public FrameBasico<wxDialog>
{
public:
    // "voltar" mostra o botao que devolve a compra para digitacao.
    FrameDiferencasCompra(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& id, bool voltar = false);

    bool Resolvidas(void) const; // todas

private:
    std::shared_ptr<ClassDatabase> database;
    ClassConferenciaCompra conferencia;
    const wxString id;
    std::vector<ClassConferenciaCompra::Diferenca> diferencas;
    std::vector<size_t> da_linha; // a diferenca de cada linha da tabela
    Grid* m_grid;
    wxStaticText* m_lblResumo;

    void Atualizar(void);
    std::vector<wxString> Escolhidos(void) const; // os produtos das linhas selecionadas
    void Resolver(const wxString& solucao);
    void UsarRecomendadas(void);
    void ContarDeNovo(void);
    void Voltar(void);
};
