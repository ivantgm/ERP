#pragma once

#include "ClassEstoque.h"
#include "FrameCadastro.h"

// Entradas, saidas, transferencias e ajustes do estoque (ver ClassEstoque). A saida e a
// transferencia sao gravadas com a quantidade negativa, e nenhum movimento, nem a exclusao de um,
// pode deixar o saldo do lote no local menor que zero.
class FrameCadastroMovimentoEstoque : public FrameCadastro
{
public:
    FrameCadastroMovimentoEstoque(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AoIniciar(Json& registro) override;
    void AntesDeEditar(const Json& registro) override;
    void AoMudarModo(void) override;
    void AntesDeGravar(Json& registro) override;
    void AoGravar(const Json& registro) override;
    void AntesDeExcluir(const Json& registro) override;
    void AoExcluir(const Json& registro) override;

private:
    ClassEstoque estoque; // com o saldo de antes de gravar
    struct Escolhas // para as quais o lote ja foi sugerido
    {
        wxString produto;
        wxString local; // so se o produto sai
        bool sai = false;
    };
    Escolhas escolhas;
    bool sugerindo = false;

    wxString LerDaTela(const char* campo); // em um lookup, o id; vazio se nao for valido
    Escolhas LerEscolhas(void);
    void AoAlterar(void);
    void SugerirLote(void);
    // A entrada de uma transferencia so muda pela saida dela.
    void RecusarEntrada(const Json& registro, const wxString& acao) const;
    void ConferirProduto(const Json& registro) const;
    void ConferirLocais(const Json& registro) const;
    void ConferirValores(Json& registro) const;
    void GuardarSaldos(const Json& registro);
};
