#pragma once

// 一句话：方块贴图图集（一张大图里排着所有方块的小贴图），负责创建、删除和绑定
class BlockAtlas {
public:
    bool create();        // 在 GPU 上生成图集纹理
    void destroy();       // 删除图集纹理
    void bind(int unit) const; // 把图集绑定到指定纹理单元

    unsigned int texture() const { return m_texture; } // 返回纹理编号

private:
    unsigned int m_texture = 0; // 图集纹理编号（0 表示还没创建）
};
