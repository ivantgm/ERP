#pragma once

#include "ConfigBanco.h"
#include "ClassDatabase.h"
#include <memory>

// Unico lugar que sabe qual classe corresponde a cada tipo de banco.
class ClassDatabaseFactory
{
public:
    static std::shared_ptr<ClassDatabase> Criar(const ConfigBanco& config);
};
