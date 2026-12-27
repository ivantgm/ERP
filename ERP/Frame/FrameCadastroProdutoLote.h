#pragma once

#include "FrameCadastro.h"

// Lotes dos produtos. O mesmo lote pode estar em varios locais. O controle de lote do produto diz o
// que e obrigatorio: "Lote e validade" so exige a validade, e "So lote", o numero.
class FrameCadastroProdutoLote : public FrameCadastro
{
public:
    FrameCadastroProdutoLote(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AntesDeGravar(Json& registro) override;
    void AntesDeExcluir(const Json& registro) override;
    void AntesDeRestaurar(const Json& registro) override;

private:
    // O mesmo lote nao se repete no produto. Sem o numero, vale a validade.
    void ConferirRepetido(const Json& registro, bool restaurando);
};
