#pragma once

#include "ClassCompra.h"
#include "FrameCadastro.h"
#include <map>
#include <memory>

class FrameParcelas;

// Entradas de compra (ver ClassCompra), digitadas a mao. Ela pode ser gravada incompleta, e so entra no estoque e no
// contas a pagar quando for efetivada (ver ClassEfetivacaoCompra).
//
// Os totais e o custo sao calculados enquanto a pessoa digita, no item e na compra.
class FrameCadastroCompra : public FrameCadastro
{
public:
    FrameCadastroCompra(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AoIniciar(Json& registro) override;
    void AntesDeEditar(const Json& registro) override;
    void AoMudarModo(void) override;
    void AntesDeGravar(Json& registro) override;
    void AoGravar(const Json& registro) override;
    void Gravar(void) override;
    void AntesDeExcluir(const Json& registro) override;
    void AoExcluir(const Json& registro) override;
    void AntesDeRestaurar(const Json& registro) override;

private:
    // O que o programa preencheu em um item aberto: isso ele pode trocar, e o que a pessoa digitou, nao.
    using Preenchidos = std::map<std::string, Json>;

    ClassCompra compra;
    std::vector<wxString> avisos; // o que nao impede de gravar, mostrado depois
    wxString plano_sugerido;
    wxButton* m_btnEfetivar;
    wxButton* m_btnEstornar;

    void Efetivar(void);
    void Estornar(void);

    void AoMudar(const Json::json_pointer& campo);
    void LerChave(void); // preenche o que esta dentro dela
    void TrocarEmpresa(void);
    void SugerirPlano(void);
    void Recalcular(const Json::json_pointer& campo);
    void GerarParcelas(void);
    void PelaCondicao(const Json& tela, const Decimal& total, const wxString& id);
    bool TrocarParcelas(const Json& tela); // pergunta, se ja houver alguma
    void UsarParcelas(FrameParcelas& janela);

    void PrepararItem(const Json::json_pointer& lista, Json& item) const;
    void AbrirItem(const Json::json_pointer& lista, PanelJson& formulario);
    void AoMudarItem(PanelJson& formulario, Preenchidos& preenchidos, const Json::json_pointer& campo);
    void AoSairDoItem(PanelJson& formulario, Preenchidos& preenchidos, const Json::json_pointer& campo);
    // Devolve false, sem mudar nada, se a pessoa digitou outro valor neste campo.
    bool Completar(PanelJson& formulario, Preenchidos& preenchidos, const std::string& campo, const Json& valor);
    void PorProduto(PanelJson& formulario, Preenchidos& preenchidos, const ClassCompra::Ligacao& ligacao);
    void RecalcularItem(PanelJson& formulario, const Json::json_pointer& campo);
    Json Lookup(const char* campo, const wxString& id, bool do_item = false); // do cabecalho, ou do item
    void Tentar(wxWindow* janela, const std::function<void(void)>& acao);
};
