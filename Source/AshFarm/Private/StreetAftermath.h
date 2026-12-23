#pragma once

class UWorld;
class UStaticMesh;

namespace StreetAftermath
{
    UStaticMesh* BuildWreck(int Variant);
    void Install(UWorld* World);
}
