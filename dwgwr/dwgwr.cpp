// 创建 R2000 图纸，在模型空间的 x 图层上画一条直线并写入 test.dwg。

#include <iostream>
#include <dwg.h>
#include <dwg_api.h>

int main()
{
  int tracelevel = 0;
  Dwg_Data *pDwgData = dwg_new_Document (R_2000, 0, 0);
  auto my_layer = dwg_add_LAYER (pDwgData, "x");
  auto mspace = dwg_model_space_object (pDwgData);
  auto mspace_ref = dwg_model_space_ref (pDwgData);
  if (!mspace)
    {
      return 1;
    }
  auto hdr = mspace->tio.object->tio.BLOCK_HEADER;

  dwg_point_3d pt1 = { 1.5, 2.5, 0.2 };
  dwg_point_3d pt2 = { 2.5, 1.5, 0.0 };
  auto line_entity = dwg_add_LINE (hdr, &pt1, &pt2);

  // 直线通过硬指针句柄引用所属图层。
  auto error = 0;
  constexpr BITCODE_RC HardPointer = 5;
  auto object = dwg_obj_generic_to_object (my_layer, &error);
  auto object_ref = dwg_add_handleref (object->parent, HardPointer,
                                       object->handle.value, object);
  line_entity->parent->layer = object_ref;
  dwg_write_file ("test.dwg", pDwgData);
  dwg_free (pDwgData);
  std::cout << "Hello World!\n";
}
