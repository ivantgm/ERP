#pragma once

#include "FrameCadastro.h"

// Aliquotas do IPI por NCM, com a TIPI ja incluida (ver DadosImpostos.h). As excecoes (Ex) tem
// uma linha cada, alem da geral do NCM.
class FrameCadastroIPI : public FrameCadastro
{
public:
    FrameCadastroIPI(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AntesDeGravar(Json& registro) override;
    void AntesDeRestaurar(const Json& registro) override;

private:
    // Outro registro igual no mesmo periodo deixaria duvida sobre qual vale.
    void ConferirPeriodo(const Json& registro);
};
