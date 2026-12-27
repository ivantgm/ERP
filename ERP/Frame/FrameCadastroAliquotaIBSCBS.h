#pragma once

#include "FrameCadastro.h"

// Aliquotas do IBS e da CBS por periodo. Sem estado nem municipio, valem para todo o pais; com
// um deles, so para ele.
class FrameCadastroAliquotaIBSCBS : public FrameCadastro
{
public:
    FrameCadastroAliquotaIBSCBS(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AntesDeGravar(Json& registro) override;
    void AntesDeRestaurar(const Json& registro) override;

private:
    // Outro registro do mesmo lugar no mesmo periodo deixaria duvida sobre qual vale.
    void ConferirPeriodo(const Json& registro);
};
