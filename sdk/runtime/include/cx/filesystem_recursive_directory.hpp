// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "filesystem_directory.hpp"

namespace std::filesystem {
class recursive_directory_iterator {
    struct traversal {
        vector<directory_iterator> stack;
        directory_options options=directory_options::none;
        bool pending=true;

        void finish()noexcept{stack.clear();pending=false;}
    };
    shared_ptr<traversal> state_;

    bool ended()const noexcept{return !state_||state_->stack.empty();}

    void initialize(const path& root,directory_options options,error_code& code){
        code.clear();
        if(unsigned(options)&~3u){cx::detail::fs::error(code,CX_EINVAL);return;}
        directory_iterator first(root,options,code);
        if(code||first==directory_iterator())return;
        auto staged=make_shared<traversal>();
        staged->options=options;
        staged->stack.push_back(std::move(first));
        state_=std::move(staged);
    }

    void advance(error_code& code){
        code.clear();
        if(ended())return;
        auto& stack=state_->stack;
        const bool descend=state_->pending;
        state_->pending=true;
        if(descend){
            const auto& entry=*stack.back();
            bool link=entry.is_symlink(code);
            if(code){
                if(code.value()==CX_EACCES && (state_->options&directory_options::skip_permission_denied)!=directory_options::none)code.clear();
                else {state_->finish();return;}
            }
            if(!link||(state_->options&directory_options::follow_directory_symlink)!=directory_options::none){
                bool directory=entry.is_directory(code);
                if(code){
                    // A dangling symbolic link has no directory to visit.
                    if((link&&(code.value()==CX_ENOENT||code.value()==CX_ENOTDIR)) ||
                        (code.value()==CX_EACCES&&(state_->options&directory_options::skip_permission_denied)!=directory_options::none))code.clear();
                    else {state_->finish();return;}
                }
                if(directory){
                    directory_iterator child(entry.path(),state_->options,code);
                    if(code){state_->finish();return;}
                    if(child!=directory_iterator()){
                        stack.push_back(std::move(child));
                        return;
                    }
                }
            }
        }
        while(!stack.empty()){
            stack.back().increment(code);
            if(code){state_->finish();return;}
            if(stack.back()!=directory_iterator())return;
            stack.pop_back();
        }
        state_->finish();
    }

public:
    using value_type=directory_entry;
    using difference_type=ptrdiff_t;
    using reference=const directory_entry&;
    using pointer=const directory_entry*;
    using iterator_category=input_iterator_tag;
    using iterator_concept=input_iterator_tag;

    recursive_directory_iterator()noexcept=default;
    explicit recursive_directory_iterator(const path& root)
        :recursive_directory_iterator(root,directory_options::none){}
    recursive_directory_iterator(const path& root,directory_options options){
        error_code code;
        initialize(root,options,code);
        if(code)cx::detail::fs::raise("recursive_directory_iterator",root,code);
    }
    recursive_directory_iterator(const path& root,error_code& code)
        :recursive_directory_iterator(root,directory_options::none,code){}
    recursive_directory_iterator(const path& root,directory_options options,error_code& code){
        initialize(root,options,code);
    }

    reference operator*()const noexcept{return *state_->stack.back();}
    pointer operator->()const noexcept{return &*state_->stack.back();}
    int depth()const noexcept{return static_cast<int>(state_->stack.size()-1);}
    directory_options options()const noexcept{return state_->options;}
    bool recursion_pending()const noexcept{return state_->pending;}
    void disable_recursion_pending()noexcept{state_->pending=false;}

    recursive_directory_iterator& increment(error_code& code){advance(code);return *this;}
    recursive_directory_iterator& operator++(){
        if(ended())return *this;
        // Preserve the path before advancing can release the traversal.
        const path current=(**this).path();
        error_code code;
        advance(code);
        if(code)cx::detail::fs::raise("recursive_directory_iterator::increment",current,code);
        return *this;
    }
    struct postincrement_proxy {
        directory_entry entry;
        const directory_entry& operator*()const noexcept{return entry;}
        const directory_entry* operator->()const noexcept{return &entry;}
    };
    postincrement_proxy operator++(int){postincrement_proxy old{**this};++*this;return old;}

    recursive_directory_iterator& pop(){
        if(ended())return *this;
        const path current=(**this).path();
        error_code code;
        pop(code);
        if(code)cx::detail::fs::raise("recursive_directory_iterator::pop",current,code);
        return *this;
    }
    void pop(error_code& code){
        code.clear();
        if(ended())return;
        auto& stack=state_->stack;
        stack.pop_back();
        state_->pending=true;
        while(!stack.empty()){
            stack.back().increment(code);
            if(code){state_->finish();return;}
            if(stack.back()!=directory_iterator())return;
            stack.pop_back();
        }
        state_->finish();
    }

    friend bool operator==(const recursive_directory_iterator& a,const recursive_directory_iterator& b)noexcept{
        if(a.ended()||b.ended())return a.ended()&&b.ended();
        return a.state_.get()==b.state_.get();
    }
};

inline recursive_directory_iterator begin(recursive_directory_iterator value)noexcept{return value;}
inline recursive_directory_iterator end(const recursive_directory_iterator&)noexcept{return {};}
}

#if !defined(CX_NATIVE_SELECTED_DIRECTORY)
namespace std::ranges {
template<>inline constexpr bool enable_borrowed_range<std::filesystem::recursive_directory_iterator> = true;
template<>inline constexpr bool enable_view<std::filesystem::recursive_directory_iterator> = true;
}
#endif
