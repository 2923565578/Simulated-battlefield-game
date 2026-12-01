#pragma once

class BlockAtlas {
public:
    bool create();
    void destroy();
    void bind(int unit) const;

    unsigned int texture() const { return m_texture; }

private:
    unsigned int m_texture = 0;
};
