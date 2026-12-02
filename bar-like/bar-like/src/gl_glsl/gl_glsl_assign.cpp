/**
 * @file gl_glsl_assign.cpp
 * This file gives the inputs, the outputs, the samplers and the blocks of a program the
 * locations and bindings that Vulkan wants written in the source, where OpenGL gives them
 * out when it links. A vertex input keeps the location its layout names or the caller asked
 * for; what the vertex stage hands to the fragment stage is matched by name, as OpenGL
 * matches it; every sampler and every block gets a descriptor binding of its own, and what
 * its layout said about OpenGL's texture unit or binding point is kept in the plan. The file
 * also strips what a uniform outside a block may not have under Vulkan, its location and its
 * initializer, and keeps both in the plan. 01-12-2026
 */

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "gl_glsl/gl_glsl_parts.h"

namespace {

/* The locations of one interface that are taken. 01-12-2026 */
struct slots_t {
    std::set<int> taken;

    void mark(int start, int count) {
        for (int i = 0; i < count; i++)
            taken.insert(start + i);
    }

    bool free_at(int start, int count) const {
        for (int i = 0; i < count; i++) {
            if (taken.count(start + i))
                return false;
        }
        return true;
    }

    /* Takes the lowest run of free locations. 01-12-2026 */
    int take(int count) {
        int start = 0;
        while (!free_at(start, count))
            start++;
        mark(start, count);
        return start;
    }
};

/* What the giving out keeps over the stages of one program. 01-12-2026 */
struct assign_t {
    assign_t(const gl_glsl_request_t &asked, gl_glsl_plan_t *kept) : request(asked), plan(kept) {}

    const gl_glsl_request_t &request;
    gl_glsl_plan_t *plan;
    /* True for a program with a geometry stage. 01-12-2026 */
    bool geometry = false;
    slots_t inputs, outputs;
    std::map<std::string, int> input_at, output_at, binding_of;
    /* What one stage hands to the next has locations of its own for each pair of stages:
    the first link leads into the fragment stage, and the second, in a program with a
    geometry stage, from the vertex stage into that. 01-12-2026 */
    slots_t varyings[2];
    std::map<std::string, int> varying_at[2];
    int next_binding = 1;  /* Binding 0 is the block of the loose uniforms. 01-12-2026 */
    /* The outputs the stage ahead of a link lacks for inputs of the stage after it.
    01-12-2026 */
    std::string missing_outputs[2];
    /* The first output of colour of the fragment stage, when it has four numbers.
    01-12-2026 */
    std::string colour_output;
    std::string fault;
};

bool is_opaque(const std::string &type) {
    for (const char *prefix : {"sampler", "isampler", "usampler", "image", "iimage", "uimage",
            "atomic_uint"}) {
        if (type.compare(0, strlen(prefix), prefix) == 0)
            return true;
    }
    return false;
}

bool is_builtin(const std::string &name) {
    return name.compare(0, 3, "gl_") == 0;
}

/* Which interface of the program a declaration belongs to. 01-12-2026 */
enum role_t { ROLE_NONE, ROLE_INPUT, ROLE_VARYING, ROLE_OUTPUT };

/* A statement that names no variable and no block, such as the one that tells a geometry
stage its primitives, belongs to no interface. 01-12-2026 */
role_t role_of(const gl_glsl_text_t &text, const gl_glsl_decl_t &decl) {
    const bool io = decl.kind == GL_GLSL_DECL_VARIABLE || decl.kind == GL_GLSL_DECL_BLOCK;
    if (!io || is_builtin(decl.type) || (decl.storage != GL_GLSL_IN && decl.storage != GL_GLSL_OUT))
        return ROLE_NONE;
    if (decl.kind == GL_GLSL_DECL_VARIABLE && (decl.names.empty() || decl.type.empty()))
        return ROLE_NONE;
    if (!decl.names.empty() && is_builtin(decl.names[0].name))
        return ROLE_NONE;
    if (decl.storage == GL_GLSL_IN)
        return text.stage == GL_GLSL_VERTEX ? ROLE_INPUT : ROLE_VARYING;
    return text.stage == GL_GLSL_FRAGMENT ? ROLE_OUTPUT : ROLE_VARYING;
}

/* Answers the link a varying of a stage belongs to: what the fragment stage reads and what
the stage ahead of it writes is the first, and what goes from the vertex stage into a
geometry stage the second. 01-12-2026 */
int link_of(const assign_t &assign, const gl_glsl_text_t &text, const gl_glsl_decl_t &decl) {
    if (!assign.geometry || text.stage == GL_GLSL_FRAGMENT)
        return 0;
    if (text.stage == GL_GLSL_VERTEX)
        return 1;
    return decl.storage == GL_GLSL_IN ? 1 : 0;
}

/* The names a declaration puts into its interface: the name of a block, or each name of a
variable. A null name stands for the block as a whole. 01-12-2026 */
struct member_t {
    std::string name;
    const gl_glsl_declarator_t *only;
};

std::vector<member_t> members_of(const gl_glsl_decl_t &decl) {
    std::vector<member_t> members;
    if (decl.kind == GL_GLSL_DECL_BLOCK) {
        members.push_back({decl.type, nullptr});
        return members;
    }
    for (const gl_glsl_declarator_t &name : decl.names)
        members.push_back({name.name, &name});
    return members;
}

/* Answers the place the caller asked for a name, or -1. 01-12-2026 */
int asked_place(const std::vector<gl_glsl_place_t> &places, const std::string &name) {
    for (const gl_glsl_place_t &place : places) {
        if (place.name == name)
            return place.location;
    }
    return -1;
}

/* Answers the locations a member takes, and notes a fault when they cannot be worked out.
What a geometry stage reads is an array with an element for each vertex of its primitive,
all at the locations of one element, so that array is not counted. 01-12-2026 */
int slots_of(assign_t *assign, const gl_glsl_text_t &text, const gl_glsl_decl_t &decl,
        const member_t &member) {
    gl_glsl_decl_t single = decl;
    const bool for_each_vertex = text.stage == GL_GLSL_GEOMETRY && decl.storage == GL_GLSL_IN
            && decl.kind == GL_GLSL_DECL_VARIABLE;
    for (gl_glsl_declarator_t &name : single.names) {
        if (for_each_vertex)
            name.array.clear();
    }
    const gl_glsl_declarator_t *only = member.only
            ? &single.names[member.only - decl.names.data()] : nullptr;
    const int slots = gl_glsl_slots(single, only, text.sizes);
    if (slots < 0 && assign->fault.empty())
        assign->fault = "the size of `" + member.name + "` cannot be worked out";
    return std::max(slots, 1);
}

/* Marks the locations that the sources name themselves, and the ones the caller asked for,
before any other is given out. 01-12-2026 */
void mark_fixed(assign_t *assign, const gl_glsl_text_t &text, const gl_glsl_decl_t &decl) {
    const role_t role = role_of(text, decl);
    if (role == ROLE_NONE)
        return;
    const gl_glsl_layout_t *written = decl.layout_of("location");
    int next = written ? atoi(written->value.c_str()) : -1;
    const int link = link_of(*assign, text, decl);
    slots_t &slots = role == ROLE_INPUT ? assign->inputs
            : role == ROLE_VARYING ? assign->varyings[link] : assign->outputs;
    auto &places = role == ROLE_INPUT ? assign->input_at
            : role == ROLE_VARYING ? assign->varying_at[link] : assign->output_at;
    for (const member_t &member : members_of(decl)) {
        const int count = slots_of(assign, text, decl, member);
        int place = next;
        if (place < 0 && role == ROLE_INPUT)
            place = asked_place(assign->request.input_places, member.name);
        if (place < 0 && role == ROLE_OUTPUT)
            place = asked_place(assign->request.output_places, member.name);
        if (place < 0)
            continue;
        places[member.name] = place;
        slots.mark(place, count);
        next = written ? place + count : -1;
    }
}

/* Writes a declaration of the interface again, one statement for each name, each with its
location, and gives a location to the names that have none yet. 01-12-2026 */
void place_io(assign_t *assign, gl_glsl_text_t *text, const gl_glsl_decl_t &decl, role_t role) {
    const int link = link_of(*assign, *text, decl);
    slots_t &slots = role == ROLE_INPUT ? assign->inputs
            : role == ROLE_VARYING ? assign->varyings[link] : assign->outputs;
    auto &places = role == ROLE_INPUT ? assign->input_at
            : role == ROLE_VARYING ? assign->varying_at[link] : assign->output_at;
    const bool reads = decl.storage == GL_GLSL_IN;
    std::string rewritten;
    for (const member_t &member : members_of(decl)) {
        const bool known = places.count(member.name) != 0;
        if (!known)
            places[member.name] = slots.take(slots_of(assign, *text, decl, member));
        gl_glsl_decl_t placed = decl;
        std::erase_if(placed.layout,
                [](const gl_glsl_layout_t &entry) { return entry.name == "location"; });
        placed.layout.insert(placed.layout.begin(),
                {"location", std::to_string(places[member.name])});
        const gl_glsl_declarator_t *only = member.only
                ? &placed.names[member.only - decl.names.data()] : nullptr;
        rewritten += gl_glsl_decl_text(placed, reads ? "in" : "out", only) + " ";
        /* An input that the stage ahead does not write is given an output there, because
        Vulkan wants every input fed. What a geometry stage reads is an array with an element
        for each vertex of its primitive, which the output is not. 01-12-2026 */
        if (!known && role == ROLE_VARYING && reads && text->stage != GL_GLSL_GEOMETRY)
            assign->missing_outputs[link] += gl_glsl_decl_text(placed, "out", only) + "\n";
        /* The first output of colour is the one at location 0, or the first element of an
        array that begins there. 01-12-2026 */
        const bool colour = role == ROLE_OUTPUT && places[member.name] == 0
                && decl.type == "vec4" && decl.type_array.empty() && member.only;
        if (colour)
            assign->colour_output = member.name + (member.only->array.empty() ? "" : "[0]");
    }
    gl_glsl_replace(&text->tokens, decl.begin, decl.end, rewritten);
}

/* Answers the descriptor binding of a sampler or a block, the same in every stage.
01-12-2026 */
int binding_for(assign_t *assign, const std::string &name) {
    const auto found = assign->binding_of.find(name);
    if (found != assign->binding_of.end())
        return found->second;
    return assign->binding_of[name] = assign->next_binding++;
}

/* Puts a binding into the layout of a declaration, and answers the binding its layout named
before, or -1. 01-12-2026 */
int set_binding(gl_glsl_decl_t *decl, int binding) {
    const gl_glsl_layout_t *written = decl->layout_of("binding");
    const int before = written ? atoi(written->value.c_str()) : -1;
    std::erase_if(decl->layout, [](const gl_glsl_layout_t &e) {
        return e.name == "binding" || e.name == "location";
    });
    decl->layout.push_back({"binding", std::to_string(binding)});
    return before;
}

/* A sampler gets its binding, one statement for each name; the texture unit its layout
names goes into the plan. 01-12-2026 */
void place_samplers(assign_t *assign, gl_glsl_text_t *text, const gl_glsl_decl_t &decl) {
    std::string rewritten;
    for (size_t i = 0; i < decl.names.size(); i++) {
        gl_glsl_decl_t placed = decl;
        const std::string &name = decl.names[i].name;
        const int unit = set_binding(&placed, binding_for(assign, name));
        if (unit >= 0)
            assign->plan->sampler_units[name] = unit;
        rewritten += gl_glsl_decl_text(placed, "uniform", &placed.names[i]) + " ";
    }
    gl_glsl_replace(&text->tokens, decl.begin, decl.end, rewritten);
}

/* A uniform outside a block loses its location and its initializer, which the plan keeps.
01-12-2026 */
void strip_uniform(assign_t *assign, gl_glsl_text_t *text, const gl_glsl_decl_t &decl) {
    gl_glsl_decl_t plain = decl;
    bool changed = false;
    if (const gl_glsl_layout_t *location = decl.layout_of("location")) {
        assign->plan->uniform_locations[decl.names[0].name] = atoi(location->value.c_str());
        std::erase_if(plain.layout, [](const gl_glsl_layout_t &e) { return e.name == "location"; });
        changed = true;
    }
    for (gl_glsl_declarator_t &name : plain.names) {
        if (name.initial.empty())
            continue;
        std::vector<double> values;
        if (gl_glsl_literal(name.initial, &values))
            assign->plan->initials[name.name] = values;
        changed = true;
    }
    if (changed)
        gl_glsl_replace(&text->tokens, decl.begin, decl.end,
                gl_glsl_decl_text(plain, "uniform", nullptr));
}

/* A block gets its binding; the binding point of OpenGL its layout names goes into the plan.
01-12-2026 */
void place_block(assign_t *assign, gl_glsl_text_t *text, const gl_glsl_decl_t &decl) {
    gl_glsl_decl_t placed = decl;
    const int point = set_binding(&placed, binding_for(assign, decl.type));
    if (point >= 0 || !assign->plan->block_points.count(decl.type))
        assign->plan->block_points[decl.type] = std::max(point, 0);
    const char *storage = decl.storage == GL_GLSL_BUFFER ? "buffer" : "uniform";
    gl_glsl_replace(&text->tokens, decl.begin, decl.end,
            gl_glsl_decl_text(placed, storage, nullptr));
}

/* Takes a statement away that declares one of the built-in variables the translator
declares itself under a name of its own, which a source may do to give gl_ClipDistance a
length; the length is kept. 01-12-2026 */
void absorb_own_name(gl_glsl_text_t *text, gl_glsl_decl_t *decl) {
    if (decl->kind != GL_GLSL_DECL_VARIABLE || decl->names[0].name.compare(0, 4, "_bl_") != 0)
        return;
    if (decl->names[0].name == "_bl_ClipDistance")
        text->clip_distances = std::max(text->clip_distances,
                std::min(8, gl_glsl_array_count(decl->names[0].array, text->sizes)));
    gl_glsl_replace(&text->tokens, decl->begin, decl->end, "");
    decl->kind = GL_GLSL_DECL_OTHER;
}

/* Rewrites one statement of a stage. 01-12-2026 */
void place_decl(assign_t *assign, gl_glsl_text_t *text, const gl_glsl_decl_t &decl) {
    const role_t role = role_of(*text, decl);
    const bool block = decl.kind == GL_GLSL_DECL_BLOCK;
    const bool in_block = decl.storage == GL_GLSL_UNIFORM || decl.storage == GL_GLSL_BUFFER;
    if (role != ROLE_NONE)
        place_io(assign, text, decl, role);
    else if (block && in_block)
        place_block(assign, text, decl);
    else if (decl.kind == GL_GLSL_DECL_VARIABLE && decl.storage == GL_GLSL_UNIFORM)
        is_opaque(decl.type) ? place_samplers(assign, text, decl)
                : strip_uniform(assign, text, decl);
    else if (decl.kind == GL_GLSL_DECL_FUNCTION && decl.names[0].name == "main")
        text->tokens[decl.names[0].name_at].text = GL_GLSL_MAIN;
}

std::string place_text(int location, const char *storage, const char *type,
        const std::string &name) {
    return "layout(location = " + std::to_string(location) + ") " + storage + " " + type + " "
            + name + ";\n";
}

/* Declares, in the head of every stage, the inputs and the outputs that took the place of
old names. What the vertex stage hands on is declared in both stages when either uses it.
01-12-2026 */
void place_old_names(assign_t *assign, std::vector<gl_glsl_text_t> *texts) {
    std::set<std::string> handed;
    int tex_coords = 0;
    for (const gl_glsl_text_t &text : *texts) {
        handed.insert(text.used.begin(), text.used.end());
        tex_coords = std::max(tex_coords, text.tex_coords);
    }
    for (gl_glsl_text_t &text : *texts) {
        const bool vertex = text.stage == GL_GLSL_VERTEX;
        const char *type = "";
        for (const std::string &name : text.used) {
            if (vertex && gl_glsl_old_input(name, &type) != GL_GLSL_INPUT_OWN)
                text.head += place_text(assign->inputs.take(1), "in", type, name);
        }
        for (const std::string &name : handed) {
            if (!gl_glsl_old_varying(name, &type))
                continue;
            /* The old names lead from the vertex stage straight into the fragment stage.
            01-12-2026 */
            if (assign->geometry && assign->fault.empty())
                assign->fault = "a value of the compatibility profile, " + name
                        + ", is not handed through a geometry stage";
            const bool array = name == "_bl_TexCoord";
            if (!assign->varying_at[0].count(name))
                assign->varying_at[0][name] = assign->varyings[0].take(array ? tex_coords : 1);
            text.head += place_text(assign->varying_at[0][name], vertex ? "out" : "in", type,
                    array ? name + "[" + std::to_string(tex_coords) + "]" : name);
        }
        if (text.stage != GL_GLSL_FRAGMENT)
            continue;
        if (text.used.count("_bl_FragColor")) {
            text.head += place_text(0, "out", "vec4", "_bl_FragColor");
            assign->colour_output = "_bl_FragColor";
        }
        for (int index : text.frag_data) {
            const std::string name = "_bl_FragData_" + std::to_string(index);
            text.head += place_text(index, "out", "vec4", name);
            if (index == 0)
                assign->colour_output = name;
        }
    }
}

/* Answers the place of a stage in the order a primitive goes through them. 01-12-2026 */
int order_of(gl_glsl_stage_t stage) {
    return stage == GL_GLSL_VERTEX ? 0 : stage == GL_GLSL_GEOMETRY ? 1 : 2;
}

/* Answers what is written ahead of a stage beside its own declarations: the outputs the
stage after it reads and it lacks, the functions that stand for old ones, and for a geometry
stage the function it emits its vertices through. 01-12-2026 */
std::string rest_of_head(const assign_t &assign, const gl_glsl_text_t &text) {
    std::string head;
    if (text.stage == GL_GLSL_VERTEX)
        head = assign.missing_outputs[assign.geometry ? 1 : 0];
    if (text.stage == GL_GLSL_GEOMETRY)
        head = assign.missing_outputs[0];
    head += gl_glsl_old_helpers(text);
    if (text.stage == GL_GLSL_GEOMETRY)
        head += gl_glsl_emit(text.clip_distances);
    return head;
}

} // namespace

std::string gl_glsl_assign(std::vector<gl_glsl_text_t> *texts, const gl_glsl_request_t &request,
        gl_glsl_plan_t *plan) {
    assign_t assign(request, plan);
    std::stable_sort(texts->begin(), texts->end(),
            [](const gl_glsl_text_t &a, const gl_glsl_text_t &b) {
                return order_of(a.stage) < order_of(b.stage);
            });
    for (const gl_glsl_text_t &text : *texts)
        assign.geometry |= text.stage == GL_GLSL_GEOMETRY;
    for (gl_glsl_text_t &text : *texts) {
        for (gl_glsl_decl_t &decl : text.decls) {
            gl_glsl_note_sizes(decl, &text.sizes);
            absorb_own_name(&text, &decl);
            mark_fixed(&assign, text, decl);
        }
    }
    for (gl_glsl_text_t &text : *texts) {
        text.head = GL_GLSL_HEAD + gl_glsl_old_head(text);
        const std::vector<gl_glsl_decl_t> decls = text.decls;
        for (const gl_glsl_decl_t &decl : decls)
            place_decl(&assign, &text, decl);
    }
    place_old_names(&assign, texts);
    for (gl_glsl_text_t &text : *texts) {
        text.head += rest_of_head(assign, text);
        text.tail = gl_glsl_tail(text.stage, assign.colour_output, text.clip_distances,
                !assign.geometry);
    }
    plan->colour_tail = !assign.colour_output.empty();
    return assign.fault;
}
