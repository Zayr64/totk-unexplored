#pragma once

#include <vector>

// What is under the aim when more than one icon is: beside it, one line each, in the order A and Left/Right go through.
namespace AimList
{
    void Destroy();
    void Render(const std::vector<int>& objects); // of Data::Objects(), nearest first
}
