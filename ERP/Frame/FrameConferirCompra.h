#pragma once

#include "ClassConferenciaCompra.h"
#include "DateTextCtrl.h"
#include "FrameBasico.h"
#include "Grid.h"
#include <memory>
#include <optional>

// A contagem da mercadoria de uma compra (ver ClassConferenciaCompra). Cada leitura e gravada na hora, para a pessoa poder parar
// e continuar depois. A tela nao mostra a quantidade da nota: as diferencas so aparecem ao concluir.
//
// Enter passa para o campo seguinte e, no ultimo, grava. O leitor de codigo de barras manda um Enter no fim.
class FrameConferirCompra : public FrameBasico<wxDialog>
{
public:
    // Lanca ERPException se ela nao estiver em conferencia.
    FrameConferirCompra(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& id);

private:
    std::shared_ptr<ClassDatabase> database;
    ClassConferenciaCompra conferencia;
    const wxString id;
    std::optional<ClassConferenciaCompra::Lido> lido; // o produto do codigo que esta na tela
    wxString codigo_lido;
    std::vector<ClassConferenciaCompra::Leitura> leituras; // na ordem da tabela
    wxTextCtrl* m_txtCodigo;
    wxStaticText* m_lblProduto;
    wxTextCtrl* m_txtQuantidade;
    wxStaticText* m_lblTotal;
    wxTextCtrl* m_txtLote;
    DateTextCtrl* m_txtValidade;
    Grid* m_grid;

    void Tentar(const std::function<void(void)>& acao);
    void Avancar(wxWindow* campo); // Enter
    void LerCodigo(void); // procura o produto, se o codigo mudou
    void Procurar(void); // pelo nome
    void MostrarProduto(void);
    void MostrarTotal(void);
    void Gravar(void);
    void Limpar(void); // para a proxima leitura
    void Atualizar(void);
    void Excluir(void);
    void Concluir(void);
};
