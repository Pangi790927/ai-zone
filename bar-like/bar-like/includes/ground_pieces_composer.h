#ifndef GROUND_PIECES_COMPOSER_H
#define GROUND_PIECES_COMPOSER_H

#ifndef BAR_LIKE_COMPOSER_H
# error "ground_pieces_composer.h registers a composer type; include bar_like_composer.h instead."
#endif

VIRT_COMPOSER_REGISTER_TYPE(BL_TYPE_GROUND_PIECES);

struct ground_pieces_parts_t;

/**
 * ground_pieces_t draws a ground without edges in square pieces around a camera. It asks the
 * ground for each piece once, through ground_t::piece, and keeps the answer on the card; a
 * piece that was not seen for long is let go. For every view it chooses the pieces the view
 * shows, out to the farthest distance the camera draws: fine pieces near the eye and pieces
 * twice as wide at each level further out, so that a cell of a piece is drawn about as wide,
 * in pixels, wherever it lies. A piece whose cells are GROUND_STEP wide is drawn with the
 * triangles RecoilEngine stands its units on, so that a unit stands on the surface that is
 * seen. Every piece has a rim that hangs down, which closes the gap that can open where a
 * finer piece meets a coarser one. 02-12-2026
 *
 * A piece is drawn with a pipeline whose vertices are 20 bytes: three floats for the place,
 * counted from the corner of the piece along x and z, four signed bytes for the direction the
 * ground faces and four unsigned bytes for its colour. Its push constants are 80 bytes for
 * the vertex and the fragment stage: the matrix that takes a vertex to the screen, and then
 * four floats: the x and the z of the corner of the piece counted from the two centre lines
 * of the grid, and the two numbers that describe the grid, as `choose` was given them.
 */
struct ground_pieces_t : public vc::object_t {
    ground_pieces_t(vc::object_t::Private priv);
    virtual ~ground_pieces_t();

    virtual vc::object_type_e type_id() const override { return BL_TYPE_GROUND_PIECES; }
    static vc::object_type_e type_id_static() { return BL_TYPE_GROUND_PIECES; }

    /**
     * create answers a drawer of a ground that keeps no piece yet. 02-12-2026
     *
     * @param dev     The device the pieces are kept on.
     * @param ground  The ground that is asked for the pieces.
     */
    static vc::ref_t<ground_pieces_t> create(vc::ref_t<vku::device_t> dev,
            vc::ref_t<ground_t> ground);

    /**
     * choose chooses the pieces a view shows, and asks the ground for those it does not keep
     * yet. The draws recorded afterwards draw these pieces. It writes to the card what it
     * asked for, so it is called while the card draws nothing: after the frame before was
     * waited for and before anything of the next is recorded. 02-12-2026
     *
     * @param cam          The camera of the view.
     * @param aspect       The width of the picture divided by its height.
     * @param rows         The height of the picture, in pixels.
     * @param cell_pixels  How many pixels wide a cell of a piece may be drawn before a finer
     *                     piece is taken in its place.
     * @param grid         The grid painted on the ground, as four numbers: the x and the z
     *                     of its two centre lines, the width of a cell, and how many cells
     *                     lie between two brighter lines.
     *
     * @return How many pieces were chosen.
     */
    int64_t choose(vc::ref_t<camera_t> cam, double aspect, double rows, double cell_pixels,
            std::vector<double> grid);

    /**
     * draw records the draws of the pieces `choose` chose last, inside the render pass that
     * is open. The viewport and the scissor box of the command buffer are the whole picture
     * of the pipeline's swapchain afterwards. 02-12-2026
     *
     * @param cbuff     The command buffer.
     * @param pipeline  The pipeline the pieces are drawn with; see above for what it reads.
     * @param layout    The layout of that pipeline.
     */
    void draw(vc::ref_t<vku::cmdbuff_t> cbuff, vc::ref_t<vku::pipeline_t> pipeline,
            vc::ref_t<vku::pipeline_layout_t> layout);

    /**
     * chosen answers the pieces `choose` chose last, as a list of five numbers for each: its
     * level, which is 0 for the finest pieces and one more for each doubling of the side,
     * the x and the z of its corner where both are least, the length of its side, and how
     * many cells the ground answered along a side. 02-12-2026
     */
    std::vector<double> chosen();

    /**
     * asked answers how many pieces the ground was asked for since the drawer was made.
     * 02-12-2026
     */
    int64_t asked();

    inline std::string to_string() const override {
        return std::format("ground_pieces_t[{}]", (void *)this);
    }

    /* What the drawer keeps; includes/ground_pieces_composer/pieces_parts.h declares it.
    02-12-2026 */
    std::unique_ptr<ground_pieces_parts_t> parts;
};

/**
 * ground_pieces_register_meta makes the drawer usable from Lua:
 * vc.ground_pieces_create(dev, ground) answers one, which has choose, draw, chosen and asked
 * as methods. 02-12-2026
 *
 * @param vs  The state the drawer is registered in.
 *
 * @return 0 on success and a negative value when a registration failed.
 */
int ground_pieces_register_meta(vc::virt_state_t *vs);

#endif
