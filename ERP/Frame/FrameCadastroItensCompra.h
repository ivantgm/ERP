#pragma once

#include "ClassCompra.h"
#include "FrameCadastro.h"
#include <functional>
#include <map>
#include <memory>

// Base da entrada de compra e do pedido de compra: o que as duas telas fazem igual. O layout tem a empresa, o fornecedor, o
// local, o plano de contas em "financeiro" e a lista "itens", com os mesmos nomes de campos.
//
// No item, o codigo do fornecedor, a unidade, o produto e o fator se completam pelo que ja foi comprado dele, e o valor
// unitario e o total se calculam um pelo outro.
class FrameCadastroItensCompra : public FrameCadastro
{
protected:
    FrameCadastroItensCompra(wxWindow* parent, const wxString& layout, std::shared_ptr<ClassDatabase> database);

    ClassCompra compra;
    wxString plano_sugerido; // pelo programa: esse ele pode trocar

    void Comecar(Json& registro); // um novo, com a empresa e o local, se houver um so, e o plano de contas
    void TrocarEmpresa(void); // o local precisa ser dela
    void SugerirPlano(void);

    void LigarItem(PanelJson& formulario); // ja aberto, para ele se completar e se calcular
    // Refaz as contas do item que esta sendo digitado, depois de a pessoa mudar este campo.
    virtual void CalcularItem(Json& item, const Json::json_pointer& campo) = 0;
    void RecalcularItem(PanelJson& formulario, const Json::json_pointer& campo);

    Json Lookup(const char* campo, const wxString& id, bool do_item = false); // do cabecalho, ou do item
    static Json Numero(const wxString& texto); // null se nao for um
    void Tentar(wxWindow* janela, const std::function<void(void)>& acao); // mostra a falha

private:
    // O que o programa preencheu em um item aberto: isso ele pode trocar, e o que a pessoa digitou, nao.
    using Preenchidos = std::map<std::string, Json>;

    void AoMudarItem(PanelJson& formulario, Preenchidos& preenchidos, const Json::json_pointer& campo);
    void AoSairDoItem(PanelJson& formulario, Preenchidos& preenchidos, const Json::json_pointer& campo);
    // Devolve false, sem mudar nada, se a pessoa digitou outro valor neste campo.
    bool Completar(PanelJson& formulario, Preenchidos& preenchidos, const std::string& campo, const Json& valor);
    void PorProduto(PanelJson& formulario, Preenchidos& preenchidos, const ClassCompra::Ligacao& ligacao);
};
