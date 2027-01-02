#pragma once

#include "ClassDevolucaoCompra.h"
#include "ClassNotaDevolucao.h"
#include "FrameCadastro.h"

// Devolucoes de compra (ver ClassDevolucaoCompra). O Novo pede a compra, e o botao Devolver da entrada de compra ja abre
// com a dela. Os itens vem todos da compra, com zero, e a pessoa so diz quanto volta de cada um. Juntar outra compra poe na
// mesma devolucao os de mais uma, do mesmo fornecedor.
//
// Os valores e o abatimento das parcelas sao calculados enquanto a pessoa digita. O abatimento que ela mudar fica como
// esta, ate o botao Sugerir.
//
// Gerar nota cria o rascunho da nota fiscal (ver ClassNotaDevolucao) e o abre na tela de Notas fiscais, onde ele e emitido. Se a
// compra foi digitada a mao, e o manifesto nao tem o XML, pede antes o arquivo.
class FrameCadastroDevolucaoCompra : public FrameCadastro
{
public:
    FrameCadastroDevolucaoCompra(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

    // Comeca a devolucao desta compra, ou abre a que ela ja tem em digitacao. Mostra as falhas.
    void Devolver(const wxString& compra);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AoLer(Json& registro) override;
    void AoIniciar(Json& registro) override;
    void AntesDeEditar(const Json& registro) override;
    void AoMudarModo(void) override;
    void AntesDeGravar(Json& registro) override;
    void AoGravar(const Json& registro) override;
    void AntesDeExcluir(const Json& registro) override;
    void AoExcluir(const Json& registro) override;

private:
    ClassDevolucaoCompra devolucao;
    Json pronta; // com o que o proximo Novo comeca
    bool abatimento_digitado = false;
    wxButton* m_btnNota;
    wxButton* m_btnEfetivar;
    wxButton* m_btnDesfazer;

    void EscolherCompra(void);
    void Comecar(const wxString& compra);
    void JuntarCompra(void); // outra, do mesmo fornecedor
    void AoMudar(const Json::json_pointer& campo);
    void Trocar(const std::function<void(Json&)>& acao); // muda os dados da tela, e mostra
    void AbrirItem(const Json::json_pointer& lista, PanelJson& formulario);
    void AoMudarItem(PanelJson& formulario, const Json::json_pointer& campo);
    void GerarNota(void); // ou mostra a que ja existe
    bool PedirXML(ClassNotaDevolucao& regras, const ClassNotaDevolucao::Falta& falta); // false se a pessoa desistiu
    void VerNota(const wxString& nota);
    void Atualizar(void); // se a nota mudou a devolucao, na outra tela
    bool DaNota(void) const;
    void Efetivar(void);
    void Desfazer(void);
    void Avisar(wxWindow* janela, const std::function<void(void)>& acao);
};
