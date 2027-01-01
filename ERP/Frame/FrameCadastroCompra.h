#pragma once

#include "ClassCompra.h"
#include "ClassImportadorCompra.h"
#include "FrameCadastro.h"
#include <wx/infobar.h>
#include <map>
#include <memory>
#include <set>

class FrameParcelas;

// Entradas de compra (ver ClassCompra), digitadas a mao ou importadas do XML da nota (ver ClassImportadorCompra). Ela
// pode ser gravada incompleta, e so entra no estoque e no contas a pagar quando for efetivada (ver ClassEfetivacaoCompra). Antes, a
// mercadoria pode ser conferida (ver ClassConferenciaCompra).
//
// Na importada, o que veio da nota fica so para consulta.
//
// Os totais e o custo sao calculados enquanto a pessoa digita, no item e na compra.
class FrameCadastroCompra : public FrameCadastro
{
public:
    FrameCadastroCompra(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

    // Comeca a entrada desta nota do manifesto, ja com o XML, ou abre a que ela ja tem. Mostra as falhas.
    void DarEntrada(const wxString& nota);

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
    std::unique_ptr<ClassImportadorCompra> nota; // da compra na tela, ao incluir ou alterar. Nulo se ela foi digitada
    Json importada; // com o que o proximo Novo comeca
    std::set<wxString> perguntados; // produtos em que a pessoa ja decidiu sobre o controle de lote
    wxInfoBar* m_avisoNota; // foi cancelada pelo fornecedor
    wxButton* m_btnConferencia;
    wxButton* m_btnEfetivar;
    wxButton* m_btnEstornar;
    wxButton* m_btnDevolver;

    void Conferencia(void);
    void Liberar(const wxString& id);
    void Efetivar(void);
    void Confirmar(const wxString& id); // a operacao, na Sefaz, depois de efetivar
    void Estornar(void);
    void Devolver(void);

    // ---- Da nota importada
    struct LotesDoItem // como a nota, ou a pessoa, deixou, na conta deste fator
    {
        Json lotes;
        Decimal fator;
        bool trocando = false;
    };
    void EscolherNota(void); // do manifesto ou de um arquivo
    void Importar(const std::string& xml);
    wxString CadastrarFornecedor(const ClassImportadorCompra& importador); // vazio se a pessoa desistiu
    void MostrarFaltas(void);
    void Travar(PanelJson& formulario, const Json& estrutura, const std::set<std::string>& livres);
    void TravarNota(void);
    void CadastrarProduto(void);
    void LigarControle(const Json& itens, wxWindow* janela);
    void AcertarLotes(PanelJson& formulario, size_t indice, LotesDoItem& lotes, const Json::json_pointer& campo);
    void ConferirAcesso(const wxString& tabela) const; // ao cadastro dela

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
