#pragma once

#include "FrameCadastro.h"

// Produtos: cada cor ou tamanho e um produto, com o seu SKU, e a familia junta os que sao
// variacoes. As listas sao os atributos, os componentes do kit, os ingredientes do composto, as
// fotos e as outras embalagens do mesmo produto.
class FrameCadastroProduto : public FrameCadastro
{
public:
    FrameCadastroProduto(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AoMudarModo(void) override;
    void AntesDeGravar(Json& registro) override;
    void AoGravar(const Json& registro) override;
    void Gravar(void) override;
    void AntesDeExcluir(const Json& registro) override;
    void AntesDeRestaurar(const Json& registro) override;

private:
    std::vector<wxString> avisos; // o que nao impede de gravar, mostrado depois

    // O custo, o markup e o preco de venda, conforme o que a pessoa digitou (ver ClassPreco).
    void AcertarPrecos(const Json::json_pointer& campo);
    void ConferirPrecos(const Json& registro);
    void ConferirSemEstoque(const Json& registro) const; // "Nao controla estoque"
    void ConferirCodigos(Json& registro);
    void ConferirMedidas(const Json& registro) const;
    void ConferirAnuncio(const Json& registro) const;
    void ConferirFiscal(Json& registro);
    void ConferirAtributos(Json& registro) const;
    // Todas as opcoes da familia preenchidas, em uma combinacao que nenhum outro produto dela tem.
    // "restaurando" nao cobra as que faltam, porque nao daria para completar.
    void ConferirFamilia(Json& registro, bool restaurando);
    void CompararComFamilia(const Json& registro); // o que deveria ser igual em toda ela
    void ConferirKit(Json& registro) const;
    void ConferirComposicao(const Json& registro) const;
    void ConferirEmbalagens(Json& registro);
    void ConferirEstoque(const Json& registro) const; // o que nao pode mudar enquanto ha saldo
    // O produto de um item do kit ou da composicao precisa existir e nao ser de um destes tipos.
    void ConferirItem(const Json& produto, const wxString& dono, const wxString& tipos_recusados, const std::string& lista) const;
    // Produto que usa este em um kit ou em uma composicao, ou vazio.
    wxString OndeEsta(const wxString& tabela, const wxString& coluna, const wxString& id) const;
    // Avisa se outro produto, ou outra embalagem, ja usa este GTIN ou codigo de barras.
    void AvisarRepetido(const wxString& codigo, const wxString& id);
};
